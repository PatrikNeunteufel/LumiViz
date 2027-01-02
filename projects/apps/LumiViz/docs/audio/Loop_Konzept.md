# LumiViz — Loop (Konzept)

> **Version:** 0.155.0  
> **Datum:** 2026-12-31 (Session 326)  
> **Typ:** Konzept — Entscheide L1 bis L8 gefallen (Patrik S108); gebaut sind
> Beleg, Kern (Fassung 2: Arrangement aus Kanälen und Clips), Kit und die
> Wiedergabe mit einem ersten Panel, das nur lädt und spielt (Stufen 2 bis
> 5b) — im Programm noch nicht gehört und nicht gesehen  
> **Status:** Entwurf  
> **Zielgruppe:** App-Entwickler  
> **Bezug:** [Composer_Konzept.md](../ui/Composer_Konzept.md) §4 (Uhr,
> Tonführung, Mixer) · [Audio_System.md](Audio_System.md)  
> **Sprache:** Deutsch

---

## 1. Ziel

Ein **Loop** ist ein kleines Arrangement in Takten, gebaut im **Loop-Panel**:
Kanäle untereinander, darin Clips. Ein Clip spielt ein Muster, das in einem
eigenen Editor-Fenster entsteht — für Drums ein Schritt-Raster nach Art des
Channel Rack von FL Studio. Was dort entsteht, liegt als Datei `.lvloop` vor
und lässt sich als **Clip in einen Audio-Kanal des Composers** legen.

Vorgaben (Patrik S108):

- **Loop-Panel:** Kanäle anlegen wie im Composer. Im Kanal entsteht ein
  leerer **Drumkit-Clip**, zu Beginn in der kürzesten Länge von 4 Takten.
  **Edit** öffnet seinen Editor; wird das Muster dort länger, wird es der
  Clip auch.
- **Sequenz:** Clips verlängern, kürzen, kopieren, verschieben. Ein Clip ist
  immer ein **Vielfaches seines Musters** lang.
- **Kopien bleiben verbunden** (L8 a): der Rechtsklick auf einen Clip bietet
  an, **die Basis zu bearbeiten** (gilt für alle verbundenen Clips) oder den
  Clip **in eine neue Basis umzuwandeln** (das Muster wird kopiert, das
  Original bleibt).
- **Später weitere Arten von Clips:** ein **Instrument-Clip**, dessen Editor
  je Zeile eine Tonhöhe hat und in dem jede Note ihre eigene Länge trägt —
  für Melodien (Piano und anderes).
- **Klangquelle der Drums:** ein mitgeliefertes Kit **und** eigene Samples je
  Spur.
- **Raster:** einstellbar — Schläge je Takt, Schritte je Schlag, Lautstärke
  je Schritt, Swing.
- **Tempo:** einstellbar, in BPM, für den ganzen Loop.
- **Als Clip im Composer:** die `.lvloop` spielt ihr ganzes Arrangement; wird
  der Clip länger gezogen, wiederholt es sich bis zum Clip-Ende.
- **Zweck:** eine Erweiterung für **eigene Songs**. Drums sind der Anfang;
  später Instrumente, Funktionsgeneratoren, Modulation, möglicherweise MIDI.
- **Allein spielbar:** das Panel hat ein eigenes Play.
- **Ablage:** die `.lvloop` ist **das ganze Arrangement** mit allen
  Einstellungen aus den Editoren — nicht ein einzelner Clip.

---

## 2. Was es schon gibt

| Baustein | Stand | Nutzen für den Loop |
|---|---|---|
| **Mixer der Engine** (Naht N12) | `createMixer`, `mixerAddSource` — eine Quelle ist heute eine **Datei** (`BassEngine.cpp`) | der Loop wird eine zweite Art Quelle |
| **Tonführung** | die Uhr führt, Quellen laufen frei, nachgesetzt wird ab 80 ms (`AudioRouting.hpp`) | hängt für `.lvloop` den Klangerzeuger ein statt einer Datei |
| **Clip** | ein Typ für Bild und Ton, verweist auf eine Datei; die Endung sagt, was er ist (`Composition.hpp`) | ein Loop-Clip braucht keinen neuen Kanal-Typ und kein neues Feld |
| **Pfade in `.lvcomp`** | relativ unter dem Ordner der Datei, sonst absolut; „File not found" beim Laden (`Composition.cpp`) | dieselbe Regel für Samples in `.lvloop` |
| **Spektrum des Tonführenden** (Naht N13) | die Visuals lesen vom Player oder vom Mixer des Composers (`MainWindow.cpp`) | wächst auf drei: dazu der Loop |

Nicht vorhanden: Sequencer, Sampler, ein Tempo oder Taktraster (die
Komposition kennt nur `gridSeconds`), eigener Code im Ton-Thread.

---

## 3. Entscheide

| Nr. | Entscheid (Patrik S108) |
|---|---|
| **L1 a** | **Lebender Klangerzeuger als Quelle im Mixer.** Der Loop rechnet seinen Ton blockweise im Ton-Thread, jeder Schlag sitzt auf das Sample genau, eine Änderung im Panel gilt ab dem nächsten Block. Der Rechenkern ist eine reine Funktion „Muster plus Stelle ergibt Samples". |
| **L2 b** | **Das BPM steht in der `.lvloop`.** Der Clip spielt die Datei ab wie einen eigenen Song; der Composer kennt kein Tempo. Zwei Loops laufen zusammen, wenn in beiden dasselbe BPM steht. *Erweitert S157 durch TP1 a (`Spielweisen_Konzept.md` §4.1): eine Tempo-Spur am Loop mit Sprung und Rampe; ohne Punkte gilt das BPM wie hier.* |
| **L3 neu** | **Die Datei ist ein Arrangement in Takten:** Kanäle, darin Clips; ein Clip spielt ein Muster und ist immer ein Vielfaches davon lang. Das Muster trägt sein Kit und seine Schritte. Der Clip im Composer spielt das ganze Arrangement und wiederholt es; der `Clip` des Composers und die `.lvcomp` bleiben unverändert. (Löst L3 c vom selben Tag ab: „Kit, Muster und Abfolge als Liste".) |
| **L8 a** | **Kopien eines Clips bleiben verbunden.** Das Muster liegt einmal in der Datei, die Clips nennen es beim Namen. Der Rechtsklick auf einen Clip bietet beides: die Basis bearbeiten (gilt für alle) oder den Clip in eine neue Basis umwandeln (das Muster wird kopiert, das Original bleibt). |
| **L4 a** | **Wer spielt, hat den Ton — Rangfolge Composer, Loop-Panel, Player.** Play im Loop-Panel hält den Player an und gibt ihn bei Stop zurück; die Visuals reagieren auf den Loop. Hat der Composer den Ton, schweigt das Loop-Panel. |
| **L5 a** | **Das mitgelieferte Kit wird gerechnet**, nicht bezogen: ein Skript erzeugt die WAV-Dateien, sie liegen unter `asset/`. Jede Spur kann stattdessen eine eigene Sample-Datei laden. |
| **L7 a** | **Play im Loop-Panel ist gesperrt, solange der Composer den Ton hat**, und sagt, warum. Liegt der Loop als Clip in der Komposition, ist jede Änderung über den Composer zu hören. Spielte das Loop-Panel gerade allein, hält es an. |
| **L6 a** | **Luft nach oben statt Begrenzer.** Die Spuren addieren sich, der Kern begrenzt nicht — wie zwei Songs im Mixer des Composers. Ein neuer Loop beginnt mit Lautstärke 0,5; das Panel bekommt eine Anzeige, die rot wird, sobald die Summe über 1 geht (Stufe 6). |
| **W1 b** (S109) | **Das Loop-Panel und der Composer teilen sich die Achse.** Maßstab, Zoom, Rollen, Mausrad, Schwenken und Mitlaufen liegen in einer gemeinsamen Basis (`lumi::ui::Axis`, `UI/widgets/Axis.hpp`), herausgezogen aus der `Timeline` des Composers; die Achse des Loop-Panels erbt davon und rechnet in Takten. Grund (Patrik): kurz sind nur die Drums — Instrumente werden länger, und kommt Gesang dazu, sind es mehrere Minuten; dafür braucht das Panel den vollen Zoom. |
| **T1 a** (S109) | **Ein Loop-Clip bleibt an der Uhr wie ein Song.** Gesetzt wird er beim Einstieg, nach einem Sprung der Uhr und bei mehr als 80 ms Abweichung — verglichen wird die Stelle des Klangerzeugers selbst. So folgen alle Quellen einem Herrn: nach einem Aussetzer landen Songs und Loops wieder an derselben Uhr. Gemessen (§6a): der Abstand schwankt um wenige Millisekunden, aus Drift wären 80 ms erst nach 40 bis 90 Minuten erreicht. |
| **T2** (S109) | **Ein Loop-Clip zählt als laufender Song**, und die `.lvloop` trägt dasselbe Tag-Schema wie ein Song (Titel, Künstler, Album, Jahr, Genre, Nummer, Songtext) — das Player-Panel, die Text-Vorlagen und Karaoke lesen dort, was sie bei einer MP3 aus der Datei lesen. |
| **I1 c** (S110) | **Der Klang eines Instrument-Clips kommt aus beiden Quellen: gerechnet oder aus einem Sample — zuerst gerechnet.** Ein gerechnetes Instrument ist ein Satz Einstellungen für einen Klangerzeuger: Schwingung (der Funktionsgenerator), Hüllkurve, Filter, Vibrato, Verstimmung, dazu eine gezupfte Saite als eigene Art. Ein Instrument aus einem Sample ist eine Tondatei, die je Note in der Tonhöhe umgerechnet wird. Die Piano-Rolle ist für beide dieselbe. Der **Instrument-Creator** ist der Editor der gerechneten Art; ein Funktionsgenerator allein ist nur deren erster Baustein. |
| **I2 b** (S110) | **Ein eigenes Instrument ist eine eigene Datei `.lvinst`** — abgelegt wie die Klänge des Kits (Patrik: „wie die Kit"). Das Muster nennt sie, wie eine Spur ihren Klang nennt: den Namen eines mitgelieferten Instruments oder den Pfad einer Datei, relativ unter dem Ordner der `.lvloop`, sonst absolut. Fehlt die Datei, schweigt das Muster, und der Bericht sagt es. (Patrik hatte zuerst a gesagt und es im selben Zug berichtigt.) |
| **I3 a** (S110) | **Auch die sieben mitgelieferten Instrumente sind Dateien**: `asset/loop/instruments/<name>.lvinst`, wie die Klänge unter `asset/loop/kit`. Das Programm liest den Ordner; im Code steht kein Instrument mehr. Ein Muster nennt ein mitgeliefertes beim Namen (`piano`), ein eigenes beim Pfad. Verworfen: b — die mitgelieferten bleiben im Code (sie klängen auch ohne den Ordner `asset`, aber es gäbe zwei Arten von Instrumenten). **Folge:** fehlt `asset/loop` neben der Exe — wie heute im Release-Paket —, schweigen alle Instrument-Clips; dieselbe offene Aufgabe wie beim Kit. |
| **F1 a** (S111) | **Schichten stehen in der `.lvinst` als Liste `layers`, die Datei trägt Fassung 2.** Oben stehen nur noch Titel und Level des ganzen Instruments; jede Schicht ist ein Eintrag mit den bisherigen Feldern, dazu `name`, `on`, `transpose`, `startOffset`, `drive`. Fassung 1 liest das Programm als Instrument mit einer Schicht; gespeichert wird immer Fassung 2; eine höhere Fassung als die eigene lehnt es ab und sagt es im Bericht. |
| **E1 a** (S111) | **Der Verzerrer gehört zum Instrument, Hall und Echo gehören ans Muster.** Der Verzerrer formt nur den Augenblickswert um und passt in den vorab gerechneten Ton: ein Regler **Drive** je Schicht, gebaut mit Stufe 10c. Hall und Echo klingen nach und stehen am Muster neben Volume und Pan — sie gelten damit auch für Drum-Muster; dafür bekommt der Rechenkern erstmals ein Gedächtnis. Das ist eine eigene Stufe nach 10c mit eigener Skizze (Stufe 12); ob sie je Muster oder je Kanal des Loop-Panels sitzen, klärt jene Skizze. **Mit E2 b (S113) überholt, was den Ort angeht:** Hall und Echo sitzen am Clip, nicht am Muster. |
| **E2 b** (S113) | **Jeder Clip im Loop-Panel trägt eigene Effekte mit allen Einstellungen** — für Drumkit- und Instrument-Clips gleich; ein Fenster für den ganzen Loop gibt es nicht. Patrik: „im Loop soll jeder Clip für sich selbst Effekte erhalten können, nicht der ganze Loop"; dafür lassen sich mehrere Clips zugleich markieren. Die Effekte sind **Reverb**, **Echo** und **Distortion**, später **Autotune** (§3.2). Skizze und Beschreibung in §4g. |
| **F2 a** (S113) | **Die Effekte stehen als Feld `effects` am Clip, die `.lvloop` trägt Fassung 3.** Je Effekt ein Eintrag mit `on` und seinen Werten (`distortion`, `echo`, `reverb`); ein Clip ohne Effekte trägt das Feld nicht. Fassung 2 wird weiter gelesen, gespeichert wird immer Fassung 3. Ein älteres LumiViz spielt eine solche Datei ohne Effekte und meldet „File was written by a newer version". Verworfen: b — die Fassung bleibt 2 (eine Datei ohne Effekte bliebe bytegleich, aber ein älteres Programm spielte einen Loop mit Effekten trocken, ohne es zu sagen). |
| **G1 b** (S113) | **Die Effekte eines Clips rechnen im Ton-Thread mit, Block für Block.** Jeder gerade klingende Clip mit Effekten hat im Klangerzeuger einen eigenen Verzerrer, ein eigenes Echo und einen eigenen Hall. Eine Änderung am Muster oder an den Effekten gilt ab dem nächsten Block. Springt die Stelle um weniger als 200 ms (das Nachsetzen nach T1 a), klingt der Nachklang unverändert weiter; springt sie weiter, werden Echo und Hall geleert — der Nachklang der Schläge davor fehlt, bis er sich neu aufgebaut hat, längstens so lange wie Decay. Der Rechenkern selbst bleibt ohne Gedächtnis; es sitzt in den Effekten. Grund (Patrik): wer gerade am Muster eines Clips arbeitet, soll nicht auf ein Neurechnen warten. Die 200 ms sind von mir gesetzt. |
| **V1 a** (S113) | **Einfügen im Drum-Editor ersetzt den Bereich.** Ctrl+V überschreibt am Ziel genau den kopierten Bereich — wo die Kopie einen Schritt hat, steht danach einer, wo sie leer ist, ist es danach leer. Im Menü des Rechtsklicks zusätzlich **Paste and keep existing steps**, das nur dazulegt. Grund: wer Takt 1 nach Takt 3 kopiert, erwartet dort dasselbe, keine Mischung. Skizze der Stufe 13 in §4i. |
| **P1 a** (S113) | **Instrumente wählt man in einem Palettenfenster wie bei der Effektkette**, nicht mehr in einer Dropdown-Liste: ein Baum nach Art, Suchfeld, Favorites, Recently used, ein Satz Beschreibung, Anspielen per Klick. Dazu Patrik: auch **Sortieren oder Filtern nach Genre** muss gehen. Beschrieben in §4h; eigene Stufe 14. |

### 3.1 Verworfen, mit Grund

- **Einfügen im Drum-Editor legt dazu** (V1 b): nichts ginge verloren, was man
  nicht gesehen hat, und zwei Figuren ließen sich übereinanderlegen — aber
  ein kopierter Takt ergäbe am Ziel eine Mischung, und Undo holt das
  Überschriebene bei a zurück. Als zweiter Eintrag im Menü bleibt es.

- **Jeden Clip mit Effekten vorab als fertigen Klang rechnen** (G1 a, meine
  erste Empfehlung): der Nachklang stimmte nach jedem Sprung auf den
  Abtastwert, und der Ton-Thread rechnete keinen Hall — aber jede Änderung am
  Muster rechnete alle Clips der Basis neu, die Effekte haben; beim
  Bearbeiten im laufenden Loop käme die Änderung verzögert (Einwand Patrik).
  Die Last im Ton-Thread, gegen die a gedacht war, ist gemessen klein (§4g).
- **Im Ton-Thread rechnen und nach einem Sprung vorrechnen** (G1 c): bei 8 s
  Decay wären acht Sekunden Ton auf einmal im Ton-Thread zu rechnen. Als
  Nachrüstung außerhalb des Ton-Threads bleibt es möglich, falls der fehlende
  Nachklang nach einem weiten Sprung stört.

- **Ein Hall und ein Echo für den ganzen Loop, Anteile je Clip oder je
  Muster und Drum-Spur** (E2 a, meine Empfehlung in zwei Fassungen): alles
  klänge in einem Raum, eine Drum-Spur könnte trocken bleiben, und der
  Ton-Thread rechnete jeden Effekt nur einmal — aber Patrik will, dass ein
  Clip einen eigenen Raum und eine eigene Echo-Zeit haben kann, unabhängig
  vom Rest des Loops.
- **Effekte je Muster** (erste Fassung, b): ein Muster nähme seinen Klang
  mit — aber zwei Clips derselben Basis klängen immer gleich.
- **Effekte je Kanal des Loop-Panels** (erste Fassung, c): der Nachklang
  liefe über Clip-Grenzen im Kanal von selbst weiter — aber ein Drum- und
  ein Instrument-Clip im selben Kanal teilten sich ungefragt die Einstellung.
- **Die Dropdown-Liste der Instrumente bleibt, mit Gruppen** (P1 b): kostet
  fast nichts und öffnet kein weiteres Fenster — aber 49 Einträge lassen sich
  so weder suchen noch anspielen, und die Liste wächst.

- **Die erste Schicht bleibt flach, weitere kommen in `layers` dazu** (F1 b):
  eine ältere Programmfassung spielte noch die erste Schicht — aber die erste
  hätte eine Sonderrolle, jedes Umsortieren, Löschen und Stummschalten müsste
  Felder zwischen oben und Liste umschichten, und die zwei Level fielen für
  sie in ein Feld zusammen. Eine ältere Fassung, die `.lvinst` kennt, gibt es
  außer dem Stand aus S110 nicht.
- **Eine Schicht weiter flach als Fassung 1 schreiben** (F1 c): die
  mitgelieferten Dateien blieben beim Speichern unverändert — dafür zwei
  Schreibweisen, beide zu testen.
- **Alle Effekte im Instrument** (E1 b): ein Instrument klänge fertig, wo
  immer man es lädt — aber Hall je Instrument ergibt in einem Loop mit fünf
  Instrumenten fünf Räume, jeder Ton wäre um die Hallfahne länger zu rechnen,
  ein Echo kennt das Tempo des Loops nicht, und die Drums blieben ohne.
- **Alle Effekte am Muster, auch der Verzerrer** (E1 c): eine Stelle für
  alles — aber der Verzerrer fehlte als Klangfarbe einer einzelnen Schicht;
  auf dem ganzen Muster reiben die Töne eines Akkords aneinander, je Ton
  bleibt er sauber.

- **Ein eigenes Instrument in der `.lvloop` selbst**, mit Export und Import
  (I2 a, meine Empfehlung): der Loop bliebe allein spielbar — aber ein
  Instrument lebte nicht von selbst in mehreren Loops, und es läge anders ab
  als die Klänge des Kits.
- **Eine Sammlung des Programms** (I2 c): derselbe Loop klänge auf zwei
  Rechnern verschieden, ohne dass die Datei es verrät.
- **Ein Loop-Clip wird nie wegen Abweichung nachgesetzt** (T1 b): kein
  Stolperer aus Drift, und zwei Loop-Clips blieben auf den Abtastwert genau
  zueinander. Aber ein Song daneben wird nach einem Aussetzer nachgesetzt und
  der Loop nicht — die zwei blieben für den Rest der Komposition versetzt.
- **Nachsetzen erst ab 250 ms** (T1 c): seltener, aber dreimal so groß.
- **Eigene Achse für das Loop-Panel, der Composer bleibt unberührt** (W1 a):
  Geometrie, Zoom und Rollen entstünden ein zweites Mal — tragbar nur,
  solange ein Loop kurz bleibt.
- **Die `Timeline` selbst benutzen und den Loop in eine `Composition`
  übersetzen** (W1 c): ein Clip hat dort eine freie Länge in Millisekunden,
  der Loop verlangt ganze Vielfache eines Musters; jede Geste wäre
  zurückzuübersetzen, und die Achse bekäme Schalter für alles, was der Loop
  nicht hat (Master-Zeilen, Kurven, Stoß-Arten).

- **Schläge einzeln aus dem Zeitgeber des Composers auslösen** (L1 c): der
  Zeitgeber läuft mit 33 ms im UI-Thread; bei 120 BPM dauert ein Sechzehntel
  125 ms. Gerechnet, nicht gemessen.
- **Vorab in einen Puffer rechnen** (L1 b): der kleinere Schritt, aber ohne
  Weg zu live gespieltem MIDI. Der Rechenkern aus L1 a rechnet auch in einen
  Puffer — für Tests und einen späteren Export.
- **Loop in die laufende Summe des Players mischen** (L4 c): der Player läuft
  nicht über einen Mixer; denselben Fall deckt der Composer mit zwei
  Audio-Kanälen.
- **Freies Sample-Paket aus dem Netz** (L5 b): Lizenz je Paket zu prüfen;
  bleibt offen, falls das gerechnete Kit nicht gefällt.
- **Weiches Begrenzen im Kern** (L6 b): färbt den Klang ungefragt, und die
  Summe aus Loop und Song kann im Mixer trotzdem über 1 gehen. Als
  abschaltbarer Effekt später denkbar.
- **Selbsttätig angleichen** (L6 c): jede neue Spur machte den ganzen Loop
  leiser.

### 3.2 Zurückgestellt (Patrik S108)

- **Tempo der Komposition** (L2 a): später zuschaltbar, an der Komposition.
- **Instrument-Clip** mit Piano-Rolle und einem Klangerzeuger für Töne: eine
  eigene Stufe nach den Drums.
- Funktionsgeneratoren, Modulation, MIDI.
- **Autotune als Effekt am Clip** (Patrik S113: darf warten): es braucht eine
  einzelne erkennbare Tonhöhe — bei einem Drumkit-Clip oder einem Akkord gibt
  es keine, und ein Instrument-Clip aus Noten ist schon gestimmt. Es kommt
  mit den **Wave-Clips** (Tonspuren wie Gesang, Wunsch Patrik S113), Stufe 15.
  Die Liste der Effekte am Clip wird so angelegt, dass es ohne Umbau
  dazukommt; die Messung des Grundtons teilt es mit **Detect** der
  Sample-Instrumente (§4h).
- **Audio-Clip als dritte Art im Loop-Panel** (Patrik S139, Erinnerung an S113):
  neben Drumkit- und Instrument-Clip ein Clip mit einer **Wellenform** — einzelne
  Samples, eine Gesangsspur „oder was auch immer". Im Editor dazu eine
  **Autotune-Spur**, nicht nur ein Effekt am Clip wie oben. Noch nicht entschieden:
  Ort der Spur, Datei, Bearbeitung der Wellenform. Bezug (Claude): die Spur Pitch
  aus [Spielweisen_Konzept.md](Spielweisen_Konzept.md) SF3 a führt eine Tonhöhe über
  der Zeit; ob die Autotune-Spur dieselbe Art Spur ist, ist zu klären.
  **Vorgemerkt** (Patrik S142, `Spielweisen_Konzept.md` §4.4): nach Freeze, das den Weg zum
  Abspielen einer Wellenform im Rechenkern mitbringt — seit S144 nach der Hammer-Saite
  (Stufe 31 ff.; in S142 war er Stufe 31).

### 3.3 Noch offen

- **Das Kit ist klein** (Patrik S108: klingt gut, ist aber noch eine kleine
  Sammlung): weitere Klänge mit demselben Skript — welche, nennt Patrik.
- **Der Drum-Editor** als eigenes Fenster: die Skizze ist gebilligt (Patrik
  S109), gebaut in Stufe 6b (§4d) — im Programm noch nicht gesehen. Mit der
  Skizze entschieden: das Panorama als zweiter Schieber in jeder Spurzeile;
  lange Muster rollen, sie stauchen nicht.
- **Das Loop-Panel mit Kanälen und Clips:** die Skizze ist gebilligt
  (Patrik S109), gebaut in Stufe 6a (§4c) — im Programm noch nicht gesehen.
- **Der Audio Browser zeigt auch `.lvloop`** (Wunsch Patrik S108): gebaut in
  Stufe 6c — die Loops des Ordners stehen hinter den Songs, der Doppelklick
  lädt ins Loop-Panel (`LoadLoopEvent`; das Panel fragt nach Ungespeichertem
  und kommt nach vorn). Ein Loop lässt sich schon ziehen (als Datei-URL);
  **annehmen** wird ihn erst der Audio-Kanal des Composers (Stufe 7) —
  Playlist, Player und Visualisierung nehmen ihn nicht, er ist kein Song.

---

## 4. Datei `.lvloop` und Rechenkern (gebaut)

Gebaut in `include/loop` und `src/loop` (`Loop.hpp`, `ComputeCore.hpp`),
Namensraum `lumi::loop`. **Fassung 2** (S108): das Arrangement aus Kanälen
und Clips, das Kit im Muster. Fassung 1 (Kit am Loop, Abfolge als Liste) gab
es nur einen Tag; sie wird nicht gelesen. **Fassung 3** (S113, F2 a): die
Effekte am Clip, siehe unter der Tabelle; Fassung 2 wird weiter gelesen,
geschrieben wird immer 3 — das Beispiel hier zeigt den Stand der Fassung 2.
JSON, Schlüssel englisch wie in `.lvcomp`:

```json
{
  "format": "lumiviz-loop",
  "version": 2,
  "bpm": 120,
  "beatsPerBar": 4,
  "stepsPerBeat": 4,
  "swing": 0,
  "volume": 0.5,
  "patterns": [
    {
      "name": "Grund",
      "kind": "drumkit",
      "bars": 4,
      "tracks": [
        { "name": "Kick",    "sound": "kit:kick",         "volume": 1,   "pan": 0,    "mute": false },
        { "name": "My Clap", "sound": "samples/clap.wav", "volume": 0.8, "pan": -0.2, "mute": false }
      ],
      "rows": [
        [1, 0, 0, 0, 1, 0, 0, 0, "… 64 Schritte, je Spur eine Zeile"],
        [0, 0, 0, 0, 1, 0, 0, 0, "…"]
      ]
    }
  ],
  "channels": [
    { "name": "Drums", "enabled": true, "clips": [
        { "pattern": "Grund", "start": 0, "repeat": 3 },
        { "pattern": "Grund", "start": 16, "repeat": 1 } ] }
  ]
}
```

| Feld | Bedeutung | Grenzen |
|---|---|---|
| `bpm` | Tempo des ganzen Loops | 20 bis 400 |
| `beatsPerBar`, `stepsPerBeat` | Raster des ganzen Loops; ihr Produkt sind die Schritte je Takt | je 1 bis 16 |
| `swing` | verzögert jeden zweiten Schritt eines Schlags, bei 1 um einen halben Schritt | 0 bis 1 |
| `volume` | Lautstärke des ganzen Loops, vor dem Pegel des Clips im Composer; Vorgabe 0,5 (L6 a); wirkt nach den Effekten der Clips und den Fadern, vor dem Limiter (seit S143, `Spielweisen_Konzept.md` WX5 a) | 0 bis 1 |
| `tags` | die Tags des Loops, dasselbe Schema wie bei einem Song (T2): `title`, `artist`, `album`, `year`, `genre`, `track`, `lyrics` (Songtext, darf LRC-Zeitmarken tragen). Alle freiwillig; der Block fehlt, wenn keins gesetzt ist. Ohne Titel gilt der Dateiname. | — |
| `patterns[]` | die Muster („Basen"): Name, Art, Länge und alles, was ihr Editor einstellt | — |
| `patterns[].kind` | Art des Musters, bestimmt den Editor: `drumkit` oder `instrument` (Noten statt Spuren, §4f) | — |
| `patterns[].bars` | Länge in Takten | 4 bis 64 |
| `patterns[].tracks[].sound` | `kit:<Name>` = Klang aus dem mitgelieferten Kit; sonst ein Pfad, relativ zur Datei, wenn das Sample unter ihrem Ordner liegt, sonst absolut | — |
| `patterns[].tracks[].volume`, `pan`, `mute` | je Spur; Panorama -1 (links) bis 1 (rechts): in der Mitte beide Seiten voll, zur Seite fällt die andere ab | 0 bis 1, -1 bis 1 |
| `patterns[].rows` | je Spur eine Zeile, je Schritt eine Lautstärke, 0 = aus | 0 bis 1 |
| `channels[]` | Kanäle mit Name und Schalter; ein Kanal nimmt Clips jeder Art auf; seit Fassung 11 (S139) `gain` = der Fader in dB, immer geschrieben, wirkt nach den Effekten der Clips | `gain` −60 … +24, −60 = still, fehlt = 0 |
| `channels[].clips[]` | `pattern` = Name des Musters, `start` = Takt (0 = der erste), `repeat` = wie oft hintereinander | `repeat` ab 1 |
| `patterns[].lanes` | seit Fassung 12 (S140, Stufe 28a): die Spuren über der Zeit eines Instrument-Musters — `sustain`, `sostenuto`, `expression`, `vibrato`, `pitch` je `[[stelle, wert], …]` (Stelle in Schritten mit Bruchteil), `switches` je Klang-Spielweise beim Namen; immer geschrieben, leer = Vorgabe des Instruments (Spielweisen_Konzept §3). **Seit Fassung 19 (S265, SPT-1):** jede Steuer-Spur ist eine Linie — vor dem ersten Punkt die Vorgabe, zwei Punkte an einer Stelle ein Sprung, die Pedale laufen als Linie; Schalter bleiben Stufen (SPT1-1 a); ältere Dateien werden beim Lesen umgestellt und klingen gleich. **Seit Fassung 21 (S280, 34m-10e, AT3-1 a):** `lines` je Linie des Kerns beim Namen (am Blech `breath`, `lip`), immer geschrieben. **Seit Fassung 22 (S281, 34m-10f-2, AZ1 a):** `breaths` — die Atemzeichen je `[stelle, dauer]` (Stelle in Schritten, Dauer in Sekunden, Vorgabe 0,3 s); jede Note, die vor dem Zeichen anschlägt und bis in den Atem klingt, endet um die Dauer vor ihm (höchstens auf 30 ms gekürzt), die Note selbst bleibt; ein Zeichen am Anfang des Musters gilt am Ende der vorigen Wiederholung; immer geschrieben. **Seit Fassung 23 (S284, 34m-10f-8, EA1 a):** je Zeichen ein Tripel `[stelle, dauer, menge]` — die Menge 0,05 … 1 des Vorrats kommt beim Einatmen zum Vorrat dazu (höchstens voll), über die Dauer als Rampe; ein Paar aus Fassung 22 atmet ganz. **Ebenfalls Fassung 22 (34m-10f-3, LV1 a, FS1-1 a):** neben `lanes` am Instrument-Muster `lungs` — `on` (Vorgabe aus: ohne Wirkung, Bit für Bit wie vorher), `capacity` (Liter, Vorgabe 4,0, 0,5 … 10), `dynamicScale` (wie die Stufen zur gespielten Dynamik stehen, Vorgabe 1, 0,1 … 2); an und an einem Instrument, das atmet: der Vorrat sinkt mit dem Fluss je Note, ein Atemzeichen füllt ihn um seine Menge, eine Lücke ≥ 0,3 s ohne Zeichen ganz, leer endet der Ton, Noten ohne Vorrat bleiben stumm; immer geschrieben. Seit Fassung 22 (34m-10f-5, ST1 a) daneben `spread` (Vorgabe aus: Bit für Bit wie vorher; an und an einem Instrument, das streut: je Vorkommen einer Note ein fester Versatz aus ihrer Saat auf der Linie des Kerns, am Blech *lip*, Standardabweichung nach dem Teilton der Taste); immer geschrieben, fehlt es: aus | Pedale und Expression 0 … 1, Vibrato 0 … 100 Cent, Pitch ±24 Halbtöne, Schalter −1/0/1; Atem 0,05 … 5 s, je Stelle eines |
| `channels[].clips[].expression` | seit Fassung 12: der Verlauf Expression über den Clip, `[[takt, wert], …]` ab dem Anfang des Clips (SK8 a), mit der Spur des Musters malgenommen; immer geschrieben, leer = 1 | 0 … 1 |
| `channels[].clips[].frozen` | seit Fassung 13 (S144, Stufe 30f, FV2 a): der Abdruck des Stands, der beim letzten Speichern eingefroren wurde; gespielt wird die Wellenform zum jetzigen Abdruck (Spielweisen_Konzept §4.4); immer geschrieben, leer = nicht eingefroren; ein anderer Wert wird beim Lesen leer, mit einer Zeile im Bericht | 40 Zeichen `0-9a-f` oder leer |

Die Datei schreibt die Schritte einer Spur auf **eine Zeile** (Qt setzte
sonst jede Zahl auf eine eigene).

**Effekte am Clip** (Fassung 3, gebaut in Stufe 12a — Modell und Datei;
gerechnet wird davon noch nichts):

```json
{ "pattern": "Grund", "start": 12, "repeat": 1,
  "effects": {
    "distortion": { "on": true,  "drive": 0.7, "tone": 0.2, "mix": 0.5 },
    "echo":       { "on": true,  "time": "1/4", "feedback": 0.6, "damping": 0.1, "mix": 0.8 },
    "reverb":     { "on": false, "size": 0.5, "decay": 3.5, "damping": 0.4, "mix": 0.25 }
  } }
```

| Feld | Bedeutung | Grenzen, Vorgabe |
|---|---|---|
| `distortion.drive`, `tone`, `mix` | Stärke, Klangfarbe (0 dunkel, 1 hell), Anteil | je 0 bis 1; 0,3 · 0,5 · 1 |
| `echo.time` | Notenwert: `1/16`, `1/8`, `1/8d` (punktiert), `1/4`, `1/2` | Vorgabe `1/8d` |
| `echo.feedback`, `damping`, `mix` | was jede Wiederholung weitergibt, Abdunkeln, Anteil | 0 bis 0,9 · 0 bis 1 · 0 bis 1; 0,4 · 0,3 · 0,35 |
| `reverb.size`, `decay`, `damping`, `mix` | Raumgröße, Nachklang in Sekunden, Abdunkeln, Anteil | 0 bis 1 · 0,2 bis 8 · 0 bis 1 · 0 bis 1; 0,5 · 1,8 · 0,4 · 0,25 |
| `on` | je Effekt; fehlt es, ist er aus | — |

Geschrieben wird nur, was von der Vorgabe abweicht: ein Clip ohne Effekte
trägt `effects` nicht, ein Effekt in Vorgabe-Stellung seinen Eintrag nicht;
ein **ausgeschalteter** Effekt mit eigenen Werten behält sie. Beim Laden
kommen die Werte in ihre Grenzen; eine unbekannte Echo-Zeit wird zur Vorgabe
und steht als `Unknown echo time '…'` im Bericht. **Von mir gesetzt, nicht
entschieden:** alle Grenzen und Vorgaben dieser Tabelle (die Skizze nannte
Platzhalter), auch die Obergrenze 0,9 für Feedback — darüber klänge ein Echo
nie aus. Die mitgelieferten Loops und ihre Erzeuger (`make_examples.py`,
`make_genres.py`) bleiben bei Fassung 2.

Im Code ist `LoopClip` seit 12a kein Aggregat mehr, sondern hat einen
Konstruktor (Muster, Start, Wiederholungen, Effekte freiwillig) — sonst
warnte clang an jeder Stelle, die einen Clip aus drei Werten anlegt.

**Verbunden** (L8 a): Clips nennen ihr Muster beim Namen. Zwei Clips mit
demselben Namen spielen dasselbe Muster; wer es ändert, ändert beide. „In
eine neue Basis umwandeln" kopiert das Muster unter einem neuen Namen.

**Ein Durchlauf** endet am Ende des letzten Clips, gleich ob sein Kanal an
ist; Lücken sind Stille. Ohne Clips ist er ein Takt lang.

**Beim Laden** (`Loop::sanitize`): Werte kommen in ihre Grenzen, jede Zeile auf
volle Länge, ein Muster ohne Namen heißt „Pattern N"; Clips werden nach Start
sortiert, bei Überlappung im selben Kanal beginnt der spätere, wo der frühere
endet. Im Bericht steht: `File not found: …` (Sample fehlt, die Spur bleibt
stumm), `Pattern not found: …` (ein Clip ohne Muster — er wird entfernt),
`Pattern name used twice: …` (das erste gilt), `Unknown pattern kind …` (ein
Muster einer Art, die diese Fassung nicht kennt — es bleibt weg).

**Rechenkern:**

- `plane(loop, rate)` übersetzt den Loop in einen `Procedure`: je **Stimme** die
  Schläge eines Durchlaufs mit Stelle in Abtastwerten und Lautstärke links
  und rechts. Eine Stimme ist eine Spur eines Musters in einem Kanal. Der
  Ablauf nennt die Klänge, die er braucht (`soundNames`), jeden einmal.
  Ändert sich der Loop, entsteht ein neuer Ablauf.
- `compute(ablauf, klaenge, von, frames, aus)` füllt einen Block. **Ohne
  Gedächtnis:** derselbe Bereich ergibt dieselben Werte, gleich in welchen
  Blöcken und von wo gerechnet wird — so lässt sich die Stelle frei setzen
  (§6). Kein Speicher, keine Datei: darf im Ton-Thread laufen.
- Die Klänge bekommt der Kern fertig in der Abtastrate des Ablaufs
  (`Sound`, Stereo), je Name einen.

**Von mir gesetzt, nicht entschieden:**

- Ein neuer Schlag schneidet den klingenden **derselben Stimme** ab, mit
  einer Blende über 64 Abtastwerte (`kCutFrames`) — wie eine
  Drum-Maschine; auch über die Wiederholungen eines Clips und über Clips
  desselben Musters im Kanal hinweg. Verschiedene Stimmen addieren sich.
- Vor dem Abtastwert 0 gibt es nichts: der erste Durchlauf beginnt ohne
  Ausklang eines früheren; ab dem zweiten reicht der Ausklang über die Grenze.
- Die Summe wird nicht begrenzt (L6 a); sie kann über 1 liegen.
- Ein Muster ist höchstens 64 Takte lang.
- Ein Kanal hat Name und Schalter, noch keine eigene Lautstärke.

**Bewusst nicht drin** (das Format trägt eine Versionsnummer): Tonhöhe je
Spur oder Schritt, Abschneiden zwischen Spuren (offene Hi-Hat),
Wahrscheinlichkeit je Schritt, Solo, Effekte, verschiedene Schrittzahlen je
Spur, ein eigenes Raster je Muster.

---

## 4a. Wiedergabe: Naht, Klangerzeuger, Kit (gebaut, Stufe 5a)

- **Naht in der Engine** (`IAudioEngine.hpp`): `IAudioGenerator` mit
  `render(out, frames)` — im Ton-Thread gerufen; `mixerAddGenerator(mixer,
  generator)` hängt ihn **angehalten** in den Mixer, mit
  `BASS_MIXER_CHAN_NORAMPIN`; angehalten, fortgesetzt und entfernt wird er wie
  jede Quelle (`setSourcePaused`, `mixerRemoveSource`). `decodeStereo(datei,
  rate, maxSeconds)` dekodiert eine Datei ganz, Stereo, auf die Abtastrate
  umgerechnet.
- **`SoundGenerator`** (`loop/SoundGenerator.hpp`): hält ein **Programm**
  (übersetzter Loop und seine Klänge, unveränderlich) und die **Stelle**.
  Ein neues Programm gilt ab dem nächsten Block. Ändert sich das Tempo, bleibt
  die Stelle im Takt (auf die neue Schrittlänge umgerechnet). Der Ton-Thread
  wartet nie auf das Panel; das abgelöste Programm wird nicht im Ton-Thread
  freigegeben.
- **`Kit`** (`loop/Kit.hpp`): `kit:<Name>` wird zu
  `asset/loop/kit/<Name>.wav`, der Ordner vom Programmordner aufwärts gesucht
  (Anker `asset/loop/README.md`, wie die anderen Asset-Ordner); erlaubt sind
  a–z, 0–9 und `_`. `loadSounds` lädt je Spur ihren Klang, höchstens 30 s;
  was sich nicht laden lässt, steht als `Sound not loaded: …` im Bericht, die
  Spur schweigt.

**Gemessen** (S108, ein Lauf): der Klangerzeuger stand nach 1210 ms bei
1210 ms Ton; `kick.wav` kommt bei 44100 Hz mit 22050 Abtastwerten an, bei
48000 Hz mit 24000.

**Nicht geprüft:** dass `mixerRemoveSource` wartet, bis ein laufender Rückruf
fertig ist — der Test sieht nur, dass danach niemand mehr ruft. **In der Doku
nachgesehen (S127, Hilfe BASS 2.4 / BASSmix 2.4 aus `externals/bass`, Seiten
`BASS_StreamFree`, `BASS_Mixer_ChannelRemove`, `STREAMPROC`, alle 302 Seiten
nach „wait“, „until … callback“, „in progress“ durchsucht):** keine Seite sagt
zu, dass `BASS_StreamFree` oder `BASS_Mixer_ChannelRemove` auf einen laufenden
`STREAMPROC` warten. `STREAMPROC` verbietet nur, aus dem Rückruf heraus den
eigenen Stream freizugeben. Bei einer anderen Art Rückruf sagt die Doku das
Gegenteil ausdrücklich: `FILECLOSEPROC` kann laufen, während `FILEREADPROC`
noch arbeitet, wenn der Stream vorher freigegeben wird. **Folge:** LumiViz
verlässt sich nicht darauf, und so ist es gebaut — die Tonführung hält den
Klangerzeuger einer entfernten Quelle noch vier Takte (`kReplacedTicks`,
rund 130 ms) und beim Freigeben, bis der Mixer fort ist; `LoopPlayer` und die
Fenster tragen ihren Klangerzeuger als Mitglied, er lebt länger als seine
Quelle. Kein Umbau nötig. Das Kit im
Release-Paket: `asset/` liegt dort nicht neben der Exe.

---

## 4b. Der Loop allein in der App (gebaut, Stufe 5b)

- **`LoopPlayer`** (`loop/LoopPlayer.hpp`): übernimmt den Ton für das Loop-Panel —
  ein eigener Mixer, darin der Klangerzeuger. **Rangfolge Composer,
  Loop-Panel, Player** (L4): führt der Composer den Ton, lehnt `start` ab,
  und ein laufender Loop hält im nächsten Takt an. Solange der Loop spielt,
  schweigt der Player; beim Anhalten spielt er weiter, wenn er vorher spielte.
  Lautstärke, Mute und Pegel des Players gelten für den Mixer des Loops.
- **Die Visuals** lesen Spektrum und Wellenform vom Mixer des Loops, solange
  er spielt (`MainWindow.cpp`, neben der Composer-Naht N13;
  `lumi::loop::audioMixer()`).
- **Panel „Loop"** (`loop/LoopPanel.hpp`, View → Panels → Loop): eine
  Datei-Zeile mit **Load…**, **Play / Stop**, eine Zeile mit BPM, Spuren,
  Takten und Dauer, die Stelle als „Bar · Step", darunter der Bericht. Der
  zuletzt geladene Loop steht nach dem Neustart wieder im Panel; gespielt
  wird nicht von selbst. Führt der Composer den Ton, ist Play gesperrt und
  sagt, warum (L7 a).
- **Play beginnt immer von vorn.** Ein geänderter Loop gilt ab dem nächsten
  Block; die Klänge werden nur neu geladen, wenn sich die Klänge der Spuren
  ändern.

**Von mir gesetzt, nicht entschieden:**

- Startet jemand den Player, während der Loop spielt, hält der Loop ihn im
  nächsten Takt wieder an (wie der Composer es tut) — der Loop hört nicht auf.
- Übernimmt der Composer, während der Loop spielt, spielt der Player nach dem
  Ausschalten des Composers nicht von selbst weiter.
- Der Spieler hängt die Playlist nicht aus (der Composer tut es): ein
  angehaltener Player wechselt den Titel nicht.

---

## 4c. Das Loop-Panel als Arrangement (gebaut, Stufe 6a)

**Aufbau** (Skizze gebilligt, Patrik S109):

- **Datei-Zeile:** Name der Datei, mit Stern bei Ungespeichertem
  („untitled", solange nie gespeichert), **New**, **Load…**, **Save**,
  **Save As…**. New, Load und das Beenden der App fragen nach, wenn
  Ungespeichertes verloren ginge — **Save / Discard / Cancel**, dieselbe
  Frage wie im Composer (`LoopPanel::mayReplace`; das Hauptfenster fragt
  über `loop/OpenLoops.hpp`, `mayQuit`). Save schreibt in die Datei des
  Loops, bei „untitled" mit dem Dialog von Save As.
- **Abspiel-Zeile:** **Play / Stop**, **BPM** als Feld, die Zeile mit Kanälen,
  Takten und Dauer, die Stelle als „Bar · Step", **Fit** (auch Ctrl+0).
- **Achse** (`loop/BarRuler.hpp`): Lineal in Takten, Kanäle als Zeilen, Clips
  als Blöcke, darunter eine Zeile „New channel". Zoom, Rollen, Mausrad,
  Schwenken und Mitlaufen wie im Composer (W1 b, Basis `lumi::ui::Axis`); die
  Zeilenhöhe merkt die App.
- **Clip-Zeile:** Basis, Takte, Wiederholungen und wie viele Clips die Basis
  spielen.

**Bedienung:**

| Geste | Wirkung |
|---|---|
| Rechtsklick auf eine freie Stelle im Kanal | **New drumkit clip** — eine neue, leere Basis „Pattern N", 4 Takte; grau, wenn dort keine 4 Takte frei sind. Dazu **Add channel** und **Zoom** |
| Rechtsklick auf einen Clip | **Edit base**, **Make new base and edit** (beide öffnen den Editor, §4d), **Duplicate**, **Rename base…**, **Delete** |
| Doppelklick auf einen Clip | wie **Edit base** |
| Rechtsklick auf einen Kanalnamen | **Rename channel…**, **Turn channel off / on**, **Delete channel** |
| Clip ziehen | verschieben in ganzen Takten, auch in einen anderen Kanal |
| Kante eines Clips ziehen | verlängern und kürzen in ganzen Mustern; links bleibt das Ende stehen |
| Entf, Ctrl+D, Esc | Clip löschen, verbundene Kopie anlegen, einen Zug abbrechen |

Jede Änderung läuft über den CommandBus der App (**Undo / Redo**) und gilt
beim Spielen ab dem nächsten Block. Der Stern vergleicht mit dem Stand der
Datei: wer zurück auf diesen Stand geht, hat nichts Ungespeichertes mehr.

**Regeln des Arrangements** (`loop/Editing.hpp`, reine Funktionen):

- Clips liegen auf ganzen Takten und überlappen sich im Kanal nicht.
- **Verschieben:** ist am Wunsch kein Platz, rückt der Clip an die nächste
  freie Kante eines Clips, der im Weg liegt — davor oder dahinter, was näher
  liegt. Er kann so über einen Clip hinwegspringen.
- **Kanten:** die Länge rastet auf das nächste Vielfache des Musters,
  mindestens eins, höchstens bis zum Nachbarn.
- **Duplicate:** die Kopie liegt hinter dem Clip, an der ersten Stelle, an die
  sie passt, und bleibt verbunden (L8 a).
- **Delete:** spielt danach kein Clip mehr die Basis, geht sie mit — sie wäre
  im Panel nicht mehr zu erreichen. Dasselbe beim Löschen eines Kanals.
- **Rename base:** gilt für alle Clips der Basis; ein vergebener Name wird
  abgelehnt.

**Von mir gesetzt, nicht entschieden:**

- **Farbe je Basis** statt je Kanal: verbundene Kopien tragen eine Farbe
  (zwölf Töne, die Farbreihen des Composers). In der Skizze gebilligt.
- Kein Schalter Edit: das Panel ist immer bearbeitbar.
- Ein Klick ins Lineal setzt nichts — Play beginnt immer von vorn.
- Beim Spielen blättert der Ausschnitt seitenweise mit der Abspielmarke; einen
  Schalter dafür gibt es nicht.
- Ein Tick der Achse ist der 960. Teil eines Takts; der feinste Maßstab sind
  240 Pixel je Takt.
- Die Achse zeigt mindestens 16 Takte und hinter dem Ende ein Viertel Luft.
- Ein neuer Kanal heißt „Channel N", New legt einen an.
- Die Rückfrage bietet seit S110 auch vor New und Load **Save** an (vorher
  nur Discard und Cancel) — angeglichen an den Composer, als die Frage beim
  Beenden dazukam.

**Nicht drin:** Kanäle am Namen umsortieren; Kopieren und
Einfügen über die Ablage; mehrere Clips zugleich wählen; ein Tooltip für
Namen, die nicht in ihre Zeile passen.

---

## 4d. Der Drum-Editor (gebaut, Stufe 6b)

Ein eigenes Fenster (`loop/DrumEditor.hpp`), geöffnet über **Edit base** am
Clip oder mit einem Doppelklick auf ihn. Es gibt **ein** Editor-Fenster: eine
andere Basis wechselt in ihm.

**Aufbau** (Skizze gebilligt, Patrik S109):

- **Kopf:** die Basis und wie viele Clips sie spielen; **Bars** (4 bis 64);
  **Play pattern**; **Peak**.
- **Grid of the whole loop:** Beats per bar, Steps per beat, Swing — sie
  gelten für alle Muster des Loops.
- **Spuren:** je Spur Stumm (M), Name, Klang (ein Klang des Kits oder
  „Sample file…"), Lautstärke, Panorama — und rechts ihre Schritte, jeder
  zweite Schlag heller, die Takte im Kopf. Lange Muster rollen.
- **Step volume:** unter den Spuren die Lautstärke je Schritt der
  angeklickten Spur, als Balken.

**Bedienung:**

| Geste | Wirkung |
|---|---|
| Klick auf einen Schritt | an (volle Lautstärke) oder aus |
| Mit gedrückter Taste weiterziehen | die überfahrenen Schritte derselben Spur bekommen denselben Zustand; gemeldet wird einmal, beim Loslassen |
| In der Zeile Step volume klicken oder ziehen | die Lautstärke des Schritts; ganz unten ist er aus, ein freier Schritt geht dabei an |
| Klick in eine Spurzeile | wählt die Spur (ihre Lautstärken stehen unten) |
| Rechtsklick auf eine Spur | **Rename track…**, **Remove track** |
| **Add track** | eine Spur „Track N" mit dem ersten Klang des Kits, den das Muster noch nicht spielt |
| **Play pattern** | spielt nur dieses Muster im Kreis; Play im Loop-Panel spielt wieder den ganzen Loop |

Jede Änderung läuft über dasselbe Undo wie im Loop-Panel und gilt beim
Spielen ab dem nächsten Block. Ein Schieber meldet beim Loslassen.

**Make new base and edit** (L8 a): das Muster wird unter „<Name> 2" (der
ersten freien Zahl) kopiert, der Clip spielt die Kopie, der Editor zeigt sie.
Spielt nur dieser eine Clip die Basis, öffnet sich einfach ihr Editor.

**Regeln** (`loop/Editing.hpp`):

- **Bars:** länger hängt Stille an, kürzer schneidet hinten ab (Undo holt es
  zurück). Die Clips der Basis werden mit ihr länger; ein Clip dahinter, in
  den einer hineinwüchse, rückt nach hinten.
- **Raster:** jeder Schritt bleibt an seiner Stelle im Takt, wo das neue
  Raster sie kennt. Ein Schlag, den es nicht mehr gibt, und ein Schritt, der
  zwischen zwei neue fällt, gehen verloren.
- **Peak** (L6 a): der größte Betrag der Summe, seit Play gedrückt oder
  zuletzt etwas geändert wurde — vor der Lautstärke des Players, gemessen im
  Klangerzeuger. Über 1 steht er rot. Ohne Wiedergabe steht ein Strich.
- Wird die Basis im Arrangement umbenannt, folgt der Editor ihr; gibt es sie
  nicht mehr (ihr letzter Clip gelöscht, ein anderer Loop geladen), schließt
  er sich.

**Von mir gesetzt, nicht entschieden:**

- Die Lautstärke je Schritt steht in einer eigenen Zeile unten, nicht im
  Schritt selbst; im Raster ist die Helligkeit des Schritts seine Lautstärke.
- „Play pattern" spielt einen Loop aus einem Kanal mit einem Clip des
  Musters; die Abspielmarke läuft dann im Editor, nicht im Arrangement.
- Der Editor ist ein Werkzeugfenster über dem Hauptfenster; seine Größe und
  Lage merkt die App **nicht**.
- Die Spitze misst nur, was gerade spielt: bei „Play pattern" das eine
  Muster, nicht den ganzen Loop.

**Nicht drin:** Spuren umsortieren; ein Schritt zum Vorhören beim Klick;
Kopieren von Takten; mehrere Editor-Fenster.

---

## 4e. Der Loop als Clip im Composer (gebaut, Stufe 7)

Eine `.lvloop` liegt in einem **Audio-Kanal** des Composers wie ein Song: aus
dem Audio Browser hineingezogen, verschoben, an den Kanten gezogen, mit
Pegelkurve und Blenden. `Clip` und `.lvcomp` sind unverändert (L3) — was ein
Clip ist, sagt die Endung seiner Datei (`composer::isLoop`).

- **Länge:** ein neuer Loop-Clip ist einen Durchlauf lang. Er hat kein Ende:
  länger gezogen wiederholt er sich, bis der Clip endet. Er trägt deshalb nie
  eine Song-Länge (`sourceMs` 0); die linke Kante verschiebt den Einsatz im
  ersten Durchlauf.
- **Im Mixer** (`composer/AudioRouting`): je Loop-Clip ein eigener
  Klangerzeuger als Quelle, zwei Sekunden vor dem Einsatz angehalten
  eingehängt; seine Klänge werden dabei geladen. Der Pegel des Clips ist die
  Lautstärke der Quelle, wie bei einem Song.
- **An der Uhr** (T1 a): gesetzt wird die Stelle des Klangerzeugers selbst —
  auf den Abtastwert genau, im Kreis des Durchlaufs gerechnet.
- **Laufender Song** (T2): der Loop meldet sich mit den Tags seiner Datei;
  seine Länge ist ein Durchlauf, seine Stelle die im laufenden Durchlauf.
- **Mit dem Loop-Panel verbunden** (L7 a, `loop/OpenLoops.hpp`): hat das Panel
  dieselbe Datei offen, spielt der Clip dessen Fassung — auch die
  ungespeicherte — und folgt jeder Änderung ab dem nächsten Takt. Ändert sich
  die Länge des Durchlaufs (Tempo, Clips), wird der Loop neu an die Uhr
  gesetzt; ändern sich die Tags, wird der Song neu gemeldet. Play im
  Loop-Panel bleibt gesperrt, solange der Composer den Ton hat.
- **In der Zeitachse:** statt einer Wellenform steht ein gestrichelter Strich
  an jeder Stelle, an der der Loop von vorn beginnt.
- **Tags bearbeiten:** Knopf **Tags…** in der Datei-Zeile des Loop-Panels,
  über Undo.

**Von mir gesetzt, nicht entschieden:**

- Ein Loop-Clip rastet in der Zeitachse wie ein Song (Kanten anderer Clips,
  Raster in Sekunden) — nicht auf die Takte des Loops.
- Der Klangerzeuger einer entfernten Quelle lebt noch vier Takte weiter, weil
  nicht belegt ist, dass `mixerRemoveSource` auf einen laufenden Rückruf wartet.
- Der Composer hängt jetzt am Namensraum `loop` und umgekehrt (das Loop-Panel
  fragt, ob der Composer den Ton hat; die Taktachse nimmt seine Farbreihen).
  **Seit S128 entschieden (Patrik, N1 b):** nur noch der Composer hängt am
  Loop — siehe „Loop-Kleinkram“, 7d.

**Nicht drin:** ein Tempo der Komposition, an dem Loops einrasten (L2 a,
zurückgestellt); ein Loop, der allein im Loop-Panel spielt, meldet sich nicht
als Song; ein Cover.

---

## 4f. Der Instrument-Clip (Stufe 9)

Entscheid I1 c: Instrumente sind gerechnet oder kommen aus einem Sample —
zuerst gerechnet. **Gebaut sind 9a** (Modell, Datei, die gerechneten
Instrumente, der Rechenkern) **und 9b** (der Editor und **New instrument
clip**) — im Programm noch nicht gesehen und nicht gehört.

### Der Instrument-Editor (Skizze gebilligt, Patrik S110 — gebaut, 9b)

`loop/InstrumentEditor.hpp`: das `NoteGrid` (es rollt selbst, Klaviatur,
Kopf und die Zeile der Lautstärken bleiben stehen) und das Fenster
`InstrumentEditor`. Das Loop-Panel wählt den Editor nach der Art der Basis
(`LoopPanel::openEditor`).

Ein eigenes Fenster wie der Drum-Editor, geöffnet über **Edit base** an einem
Instrument-Clip oder mit einem Doppelklick auf ihn; es heißt „Instrument
pattern: <Basis>".

- **Kopf:** die Basis und wie viele Clips sie spielen; **Bars**; **Play
  pattern**; **Peak** — wie im Drum-Editor.
- **Instrument-Zeile:** die Auswahl **Instrument** (Piano, Synth Strings, Synth Violin,
  Guitar, Bass, Organ, Lead), daneben **Volume**, **Pan** und **M** (stumm).
  Ein Muster spielt genau ein Instrument, mehrere Töne zugleich.
- **Klaviatur und Raster:** links die Tasten (schwarze dunkel, die C
  beschriftet), rechts die Schritte des Loops mit den Takten im Kopf. Eine
  Note ist ein Balken in der Zeile ihrer Tonhöhe, so lang wie sie dauert.
  Das Raster rollt waagrecht (lange Muster) und senkrecht: **sechs Oktaven,
  C1 bis C7** (Patrik S110: mehrere Oktaven); das Fenster geht bei C3 bis C5
  auf.
- **Note volume:** unter dem Raster die Lautstärke je Note als Balken, wie
  Step volume im Drum-Editor.

| Geste | Wirkung |
|---|---|
| Klick auf eine freie Stelle | eine Note von einem Schritt Länge |
| Rechte Kante einer Note ziehen | ihre Länge, in ganzen Schritten |
| Note ziehen | verschieben in Zeit und Tonhöhe |
| Rechtsklick auf eine Note, Entf | löschen |
| Klick auf eine Taste | spielt den Ton an |
| In der Zeile Note volume klicken oder ziehen | die Lautstärke der Note |

Im Loop-Panel bietet der Rechtsklick auf eine freie Stelle neben **New
drumkit clip** auch **New instrument clip**.

**Gebaut wie die Skizze, dazu von mir gesetzt, nicht entschieden:**

- Beim Setzen einer Note weitergezogen wird sie gleich länger.
- Eine neue Note hat volle Lautstärke; leiser als 0,05 wird keine (ohne
  Lautstärke gäbe es sie nicht).
- Die Zeile unten stellt alle Noten, die an dem Schritt beginnen — außer eine
  von ihnen ist angeklickt, dann nur sie. Sie heißt im Fenster „Note vol.":
  die Spalte der Klaviatur ist für „Note volume" zu schmal.
- Das Mausrad rollt die Tonhöhen, mit Shift die Zeit; zoomen lässt sich das
  Raster nicht (ein Schritt ist 16 Pixel breit, eine Tonhöhe 14 hoch).
- Eine Note lässt sich nicht auf den Einsatz einer anderen derselben Tonhöhe
  schieben; überlappen dürfen sich zwei Noten einer Tonhöhe.
- **Anspielen einer Taste:** der Spieler des Panels spielt für einen Schlag
  einen Loop aus dieser einen Note — der Player pausiert so lange, wie bei
  Play. Spielt gerade der Loop oder ein Muster, oder hat der Composer den
  Ton, geschieht nichts. Beim Setzen oder Verschieben einer Note klingt
  nichts.
- Je Art gibt es **ein** Editor-Fenster: Drum-Editor und Instrument-Editor
  können zugleich offen sein.
- Das Raster des ganzen Loops (Schläge, Schritte, Swing) steht nur im
  Drum-Editor. *(Bis S168; seit Stufe 15a im Kopf des Loop-Panels neben BPM,
  die Editoren zeigen es nur an — RS1 a, §4p.)*
- Größe und Lage des Fensters merkt die App nicht.

**Nachgebessert (S110, Rückmeldung Patrik nach dem ersten Blick: Tasten
anspielen und Notenlängen ziehen):** beides war gebaut, aber schwer zu
finden. Der Griff am Ende einer Note ist jetzt ein Drittel der Note breit
(mindestens 5, höchstens 9 Pixel) und der Mauszeiger zeigt ihn (Doppelpfeil
an der Kante, Kreuz auf der Note, Hand auf der Klaviatur); eine gedrückte
Taste leuchtet; und neben **M** steht, warum die Tasten gerade stumm bleiben
(„The Composer plays the audio — keys and Play pattern are silent", „Keys are
silent while the loop plays"). Ob es bei Patrik daran lag, ist nicht
geklärt — im Programm nicht nachgestellt.

**Nicht drin:** mehrere Noten zugleich wählen; Kopieren und Einfügen; ein
Zoom; Vorhören beim Setzen; die Abspielmarke rollt den Ausschnitt nicht mit.

**Nicht gemessen:** beim Bearbeiten im laufenden Loop lädt der Spieler bei
jeder Änderung, die einen neuen Ton braucht, **alle** Klänge neu (auch die
des Kits) — ob das zu hören ist, weiß ich nicht.

### Der Instrument-Creator (Stufe 10b — Skizze gebilligt, Patrik S110; gebaut)

`loop/InstrumentCreator.hpp`. Der Creator arbeitet an einer **Kopie**; erst
**Save** schreibt die Datei. Speichert er, nennt die Basis des
Instrument-Editors danach seine Datei (ein Schritt für Undo: „Change
instrument"); wer den Loop gerade spielt, rechnet die Töne neu.

**Gebaut wie die Skizze, dazu von mir gesetzt, nicht entschieden:**

- **Save** neben Save as...: es schreibt in die eigene Datei und ist grau,
  solange es keine gibt — ein mitgeliefertes Instrument lässt sich nur unter
  neuem Namen speichern.
- Bei **Sine** stehen die Regler der Obertöne (2. bis 9. Teilton) **neben**
  Voices und Detune, nicht statt ihrer: der Klangerzeuger kennt beides
  zugleich. Bei **Plucked string** bleiben nur Attack, Release, Damping und
  Level — den Rest kennt die Saite nicht.
- Die zwei Bilder zeigen **eine** Stimme ohne Vibrato: drei verstimmte
  Stimmen schweben, im Bild sähe man die Schwebung statt Wellenzug und
  Hüllkurve. **Peak** gilt für den Ton, wie er klingt (C4, 600 ms).
- **Anspielen:** die Kopie kommt — auch ungespeichert — in eine
  Vorhör-Datei im Ordner für Zwischendateien, und der Spieler des Panels
  spielt sie einen Schlag lang (wie die Tasten des Instrument-Editors: der
  Player pausiert so lange; spielt der Loop, bleibt es stumm).
- Im Creator gibt es kein Undo, nur **Reset**. Beim Schließen mit
  Ungespeichertem fragt er (Save / Discard / Cancel).
- Zeigt der Instrument-Editor eine andere Basis, schließt sich der Creator.
- Die Regler reichen weniger weit als die Datei erlaubt (Attack bis 1 s,
  Decay bis 5 s, Release bis 3 s, Cutoff bis zum 32-fachen); ein Wert
  außerhalb oder zwischen zwei Stellungen bleibt stehen, bis jemand an
  seinem Regler zieht.
- **Load instrument...** im Instrument-Editor nimmt eine `.lvinst` für die
  Basis; in der Auswahl steht sie als „Titel (Dateiname)".

**Nicht drin:** hören, was man einstellt, **während** das Muster spielt (die
Töne des laufenden Loops ändern sich erst mit Save); eine Resonanz am
Filter; ein eigener Ordner des Benutzers in der Auswahl.

Die Skizze:

Ein eigenes Fenster „Instrument: <Name>", geöffnet im Instrument-Editor über
**Edit instrument...** neben der Auswahl. Ein mitgeliefertes Instrument wird
dabei zur Vorlage einer eigenen Kopie. Ablage nach I2 b: eine Datei
`.lvinst`, die das Muster beim Pfad nennt.

- **Kopf:** **Name**; „based on <Vorlage>"; **Reset** (zurück auf die
  Vorlage); **Save as...** (schreibt die `.lvinst`); **Peak**.
- **Oscillator:** **Waveform** (Sine, Triangle, Saw, Square, Plucked string),
  **Voices** (1 bis 3), **Detune**. Bei Sine stehen statt Voices und Detune
  die Regler der Obertöne, bei Plucked string ein Regler **Damping**.
- **Envelope:** **Attack**, **Decay**, **Sustain**, **Release**.
- **Filter:** **Cutoff** (als Vielfaches des Grundtons), **Envelope** (wie
  weit die Hüllkurve ihn öffnet).
- **Vibrato:** **Rate**, **Depth**, **Delay**; darunter **Level**.
- **Rechts:** „One cycle" — das Bild einer Schwingung; „Envelope of a note" —
  die Hüllkurve mit der Stelle, an der die Note endet; darunter eine kleine
  Klaviatur (C3 bis C5): ein Klick spielt den Ton mit den Einstellungen, wie
  sie gerade stehen.

### Instrumente aus Schichten (Stufe 10c — Skizze gebilligt, Patrik S111; gebaut)

Wunsch Patrik S110: mehrere Charakteristiken in einem Instrument überlagern.
Ein Instrument trägt dafür **Schichten** — jede ein voller Satz der heutigen
Einstellungen; beim Rechnen eines Tons werden sie addiert. Das Format
`.lvinst` dazu: Entscheid **F1 a** (§3), beschrieben unter „Die gerechneten
Instrumente".

**Gebaut wie die Skizze, dazu von mir gesetzt, nicht entschieden:**

- **Drive** steht in der Gruppe Filter, unter Envelope; 0 ist aus, der Regler
  reicht bis 100 %. Gerechnet als `tanh(8·Drive·x) / tanh(8·Drive)` auf dem
  Wert nach dem Filter und vor der Hüllkurve: der Betrag wächst nicht, der
  Klang wird dichter. Er gilt auch für die gezupfte Saite.
- **Transpose** −24 bis +24 Halbtöne; **Start offset** 0 bis 1000 ms, der
  Regler in Schritten von 5 ms.
- Eine Schicht mit Start offset **endet mit der Note**: sie klingt um den
  Versatz kürzer. Ist die Note kürzer als der Versatz, bleibt von der Schicht
  ein Anschlag von einer Millisekunde und ihr Ausklang.
- Der Klang ist so lang wie die längste Schicht. Ist **keine** Schicht an,
  ist er still und so lang wie die Note.
- **Add layer from instrument...** öffnet ein Menü: die mitgelieferten
  Instrumente, darunter **From file...**. Eine Schicht ohne Namen bekommt den
  Titel ihres Instruments; die Lautstärke des ganzen Quell-Instruments wandert
  in die Lautstärke der Schicht. Was über vier Schichten ginge, bleibt weg.
- Bei vier Schichten sind Add layer, Add layer from instrument... und
  Duplicate grau; bei einer ist Remove grau.
- Die Legende unter den Bildern („Solid: all layers · dashed: selected
  layer") und der Haken Selected layer only stehen nur bei mehr als einer
  Schicht zur Verfügung. Beide Kurven teilen sich einen Maßstab.
- In der Liste steht eine Schicht ohne Namen als „Layer n", mit Namen als
  „n Name".
- Der Regler **Level** der Schicht behält die Kennung `creatorLevel`; der des
  ganzen Instruments heißt `creatorMasterLevel`.

**Nicht gemessen:** die Rechenzeit — jede Schicht wird je Ton einzeln
gerechnet, ein Instrument mit vier Schichten kostet beim Laden der Klänge
rund das Vierfache.

**Sechzehn Instrumente aus Schichten** (Wunsch Patrik S111: weitere, auch
ganz ungewöhnliche) liegen unter `asset/loop/instruments`, dazu fünf
Beispiel-Loops; erzeugt von `asset/loop/make_examples.py`, beschrieben in
`asset/loop/README.md`. Wie alle nach Rechnung eingestellt, nicht nach Gehör.

**Neunzehn Beispiel-Loops nach Genre** (Wunsch Patrik S111) liegen unter
`asset/loop/genres`, mit **neunzehn weiteren Instrumenten** — darunter
Cowbell, Conga und Clave als Schlagwerk, weil das Kit nur sechs Klänge hat;
erzeugt von `asset/loop/make_genres.py`. Mitgeliefert sind damit
neunundvierzig Instrumente.

Die Skizze — das Fenster des Instrument-Creators, links um eine Spalte
erweitert:

- **Kopf:** wie heute Name, „based on <Vorlage>", Reset, Save, Save as...;
  dazu **Level** für das ganze Instrument neben **Peak**. Peak gilt für die
  Summe aller eingeschalteten Schichten.
- **Links, „Layers":** die Liste der Schichten. Je Zeile ein **Haken**
  (schaltet die Schicht stumm, ohne sie zu löschen), Nummer und **Name**, die
  Schwingung, darunter Lautstärke und Versatz („Level 35 % · +12 st"). Ein
  Klick auf eine Zeile wählt die Schicht; die Mitte zeigt ihre Regler.
  Darunter:
  - **Add layer** — eine neue Schicht mit Grundeinstellung (Sine, eine
    Stimme).
  - **Add layer from instrument...** — die Einstellungen eines vorhandenen
    Instruments als neue Schicht, aus der Liste der mitgelieferten oder aus
    einer `.lvinst`. Kopiert, nicht verbunden; hat das gewählte Instrument
    selbst mehrere Schichten, kommen alle dazu.
  - **Duplicate**, **Remove** (grau bei nur einer Schicht), **▲ ▼** für die
    Reihenfolge.
- **Mitte, „Layer n":** was nur die Schicht betrifft — **Name**, **Level**,
  **Transpose** (−24 bis +24 Halbtöne), **Start offset** (die Schicht setzt
  so viele Millisekunden nach dem Anschlag ein; kein Echo). Darunter die
  heutigen Gruppen Oscillator, Envelope, Filter, Vibrato unverändert, jetzt
  je Schicht; dazu **Drive** (der Verzerrer, E1 a).
- **Rechts:** „One cycle" und „Envelope of a note" zeigen die **Summe** aller
  Schichten als Linie und die gewählte Schicht gestrichelt, mit Legende
  („all layers", „selected"). Die Klaviatur C3 bis C5 spielt alle
  eingeschalteten Schichten; der Haken **Selected layer only** darunter lässt
  die gewählte allein hören.

**Mit der Skizze gebilligt (von mir vorgeschlagen):** Start offset je
Schicht; höchstens **vier** Schichten (jede wird je Ton einzeln gerechnet —
die Rechenzeit ist nicht gemessen); kein Fein-Versatz in Cent je Schicht
(Detune gibt es innerhalb einer Schicht); kein Panorama je Schicht; ein
Instrument mit einer Schicht sieht aus wie heute, nur mit der Liste links,
und die vierzehn mitgelieferten klingen wie vorher.

**Nicht in der Skizze gezeigt, mit E1 a dazugekommen:** der Regler Drive —
wo er in der Mitte steht und wie weit er reicht, setze ich beim Bau.

### Modell und Datei (gebaut, 9a)

Ein Muster der Art `instrument` trägt statt Spuren und Zeilen:

```json
{
  "name": "Melody",
  "kind": "instrument",
  "bars": 4,
  "instrument": "piano",
  "volume": 1,
  "pan": 0.1,
  "mute": false,
  "notes": [
    [0, 4, 76, 0.9],
    [4, 2, 72, 0.7]
  ]
}
```

| Feld | Bedeutung | Grenzen |
|---|---|---|
| `instrument` | der Name eines mitgelieferten Instruments (`piano`, `synth_strings`, `synth_violin`, `guitar`, `bass`, `organ`, `lead` — die Dateien unter `asset/loop/instruments`) **oder** der Pfad einer eigenen Datei `.lvinst`, relativ, wenn sie unter dem Ordner der `.lvloop` liegt, sonst absolut (I2 b); fehlt die Angabe, gilt `piano` | — |
| `volume`, `pan`, `mute` | für das ganze Muster, wie bei einer Spur | 0 bis 1, -1 bis 1 |
| `notes[]` | je Note eine Zeile: **Schritt** (0 = der erste des Musters), **Länge** in Schritten, **Tonhöhe** als MIDI-Nummer (60 = C4, 69 = A4), **Lautstärke** | Länge ab 1, Tonhöhe 24 bis 96 (C1 bis C7), Lautstärke über 0 bis 1 |

Die Fassung der Datei bleibt 2: eine ältere LumiViz-Fassung meldet „Unknown
pattern kind 'instrument'" und lässt das Muster weg.

**Beim Laden** (`Loop::sanitize`): Noten kommen in ihre Grenzen und stehen nach
Schritt, dann Tonhöhe sortiert; je Schritt und Tonhöhe bleibt eine; eine
Note, die über das Ende des Musters reicht, wird kürzer; eine, die dahinter
beginnt oder keine Lautstärke hat, geht. Ein unbekanntes Instrument bleibt in
der Datei stehen und schweigt: „Instrument not found: …" im Bericht.

**Raster ändern** (`setGrid`): der Einsatz einer Note bleibt an seiner
Stelle im Takt, wo das neue Raster sie kennt — sonst geht die Note; ihre
Länge bleibt dieselbe Zeit, auf ganze Schritte gerundet.

### Die gerechneten Instrumente (gebaut, 9a)

`loop/Instrument.hpp`. Ein Instrument besteht aus einer bis vier
**Schichten** (`Layer`, Stufe 10c); jede ist ein Satz Einstellungen — das,
was der Instrument-Creator offenlegt. Seit Stufe 10a ist es **eine Datei
`.lvinst`** (I2 b, I3 a), seit 10c in **Fassung 2** (F1 a):

```json
{
  "format": "lumiviz-instrument",
  "version": 2,
  "title": "House Piano Wide",
  "level": 0.8,
  "layers": [
    {
      "name": "Body", "on": true, "level": 1, "transpose": 0, "startOffset": 0, "drive": 0,
      "waveform": "saw",
      "harmonics": [],
      "voices": 3,
      "detune": 9,
      "attack": 160, "decay": 400, "sustain": 0.85, "release": 420,
      "filterCutoff": 6, "filterEnvelope": 0,
      "vibratoRate": 5, "vibratoDepth": 6, "vibratoDelay": 300,
      "damping": 0.996
    }
  ]
}
```

**Fassung 1** trägt die Felder einer Schicht flach auf oberster Ebene, ohne
`layers`. Das Programm liest sie als Instrument mit **einer** Schicht; ihr
`level` wird die Lautstärke der Schicht, das Instrument selbst steht auf 1 —
der Klang ist zahlengleich. Die vierzehn Instrumente aus S110 liegen weiter
in Fassung 1 vor. **Geschrieben wird immer Fassung 2.** Eine **höhere**
Fassung als die eigene liest das Programm nicht: das Muster schweigt, im
Bericht steht „Instrument needs a newer LumiViz: …" (`kInstrumentFormatVersion`).
Das Programm aus S110 prüfte die Nummer nicht — es spielt eine Datei der
Fassung 2 ohne Meldung als reinen Sinus.

| Feld | Bedeutung | Grenzen |
|---|---|---|
| `title` | wie das Instrument im Programm steht; ohne Titel der Dateiname | — |
| `level` (oben) | Lautstärke des ganzen Instruments | 0 bis 1 |
| `layers[]` | die Schichten; fehlt die Liste, gilt eine mit Grundeinstellung | 1 bis 4, weitere bleiben weg |
| `name` | wie die Schicht in der Liste steht; leer = „Layer n" | — |
| `on` | aus = stumm, bleibt im Instrument | — |
| `transpose` | so viele Halbtöne liegt die Schicht neben der Note | -24 bis 24 |
| `startOffset` | so viele Millisekunden nach dem Anschlag setzt sie ein | 0 bis 1000 |
| `drive` | der Verzerrer (E1 a), 0 = aus | 0 bis 1 |
| `waveform` | `sine`, `triangle`, `saw`, `square` oder `string` (die gezupfte Saite) | — |
| `harmonics` | nur `sine`: die Anteile des 2., 3., … Teiltons | höchstens 16, je -1 bis 1 |
| `voices`, `detune` | gleiche Schwingungen übereinander; so viele Cent liegen die äußeren daneben | 1 bis 3; 0 bis 100 |
| `attack`, `decay`, `release` | Hüllkurve, in Millisekunden | 0 bis 5000, `decay` bis 10000 |
| `sustain` | Pegel, solange die Note dauert | 0 bis 1 |
| `filterCutoff`, `filterEnvelope` | Tiefpass als Vielfaches des Grundtons (0 = offen); so viele Vielfache öffnet die Hüllkurve dazu | 0 bis 64 |
| `vibratoRate`, `vibratoDepth`, `vibratoDelay` | Hertz, Cent, Millisekunden bis zur vollen Tiefe | 0 bis 20; 0 bis 100; 0 bis 5000 |
| `pitchRange` | seit Fassung 14 (S140, Stufe 28c-1b, SK3 a): so weit folgt die Schicht der Spur Pitch eines Musters, in Halbtönen nach oben und unten; immer geschrieben, fehlt = 2 (Spielweisen_Konzept §3) | 0 bis 24 |
| `damping` | nur `string`: größer klingt länger | 0,9 bis 0,9999 |
| `level` (in der Schicht) | Lautstärke der Schicht | 0 bis 1 |

Die mitgelieferten liest das Programm einmal aus `asset/loop/instruments`
(nach Titel sortiert); eine eigene Datei liest es jedes Mal, wenn Klänge
geladen werden. Wird eine Instrument-Datei im Programm gespeichert
(`saveInstrument`), zählt `instrumentRevision()` weiter — Spieler und
Tonführung rechnen die Töne dann neu, auch wenn die Noten gleich blieben.
Eine von außen geänderte Datei bemerkt das Programm erst beim nächsten Laden
der Klänge.

Die Bausteine:

| Baustein | Einstellungen |
|---|---|
| **Schwingung** (der Funktionsgenerator) | Sinus mit frei gesetzten Obertönen, Dreieck, Säge, Rechteck — als Wellenzug ohne Teiltöne über der halben Abtastrate; oder die **gezupfte Saite** (Karplus-Strong) |
| **Stimmen** | eine bis drei gleiche Schwingungen, leicht gegeneinander verstimmt |
| **Hüllkurve** | Anstieg, Abfall, Halten, Ausklang |
| **Filter** | Tiefpass, dessen Grenze der Tonhöhe folgt; die Hüllkurve kann ihn öffnen |
| **Vibrato** | Geschwindigkeit, Tiefe, Einsatz |

| Instrument | Wie gerechnet |
|---|---|
| Piano | Sinus mit fünf Obertönen, harter Einsatz, klingt über anderthalb Sekunden ab — klingt nach E-Piano |
| Synth Strings (bis S323 Strings) | drei verstimmte Sägen, weicher Einsatz, langer Ausklang, leichtes Vibrato |
| Synth Violin (bis S323 Violin) | eine Säge, heller, mit deutlichem Vibrato, das nach dem Einsatz anwächst |
| Guitar | die gezupfte Saite |
| Bass | Säge mit Tiefpass, den die Hüllkurve kurz öffnet |
| Organ | Sinus mit Obertönen wie Zugriegel, steht, solange die Note dauert |
| Lead | Rechteck mit Vibrato |

Dazu sieben Instrumente für **House** (Wunsch Patrik S110, als Dateien
dazugelegt — am Programm war dafür nichts zu ändern): House Piano, House
Organ, Chord Stab, Warm Pad, Sub Bass, Acid Bass, Pluck; Beschreibung in
`asset/loop/README.md`, Beispiel `asset/loop/house_demo.lvloop` (124 BPM,
24 Takte). Der Acid Bass hat **keine Resonanz** — der Filter des
Klangerzeugers kennt keine; das wäre ein neuer Baustein.

**Im Rechenkern:** jede Note wird **vorab** in einen Klang gerechnet
(`renderTone`: so lang wie die Note, danach der Ausklang, am Ende bei null)
und vom Kern gespielt wie der Schlag eines Drumkits — der Kern bleibt ohne
Gedächtnis, obwohl Filter und Saite eines haben. Ein Ton heißt unter den
Klängen `inst:<Instrument>:<Tonhöhe>:<Dauer in ms>`; je Tonhöhe und Dauer
gibt es einen. Jeder Ton ist eine eigene Stimme: ein Akkord klingt zusammen,
nur derselbe Ton schneidet sich selbst ab. Die Dauer hängt am Tempo — ändert
sich das BPM, werden die Töne neu gerechnet.

**Von mir gesetzt, nicht entschieden:**

- Der Umfang C1 bis C7; ein Ton ist höchstens 30 s lang.
- Die Einstellungen der sieben Instrumente — nach Rechnung, **nicht nach
  Gehör**: ich höre sie nicht. Hörproben schreibt der Test mit
  `LUMIVIZ_INSTRUMENT_WAV=<Folder>`.
- Eine Note endet spätestens am Ende ihres Musters; nur ihr Ausklang reicht
  darüber.
- Beide Seiten eines Tons sind gleich (kein Stereo im Instrument); das
  Panorama gilt für das ganze Muster.
- Der Pegel eines Tons liegt bei höchstens rund 0,5: Akkorde addieren sich
  (L6 a).

**Nicht gemessen:** wie lange das Rechnen der Töne bei einem großen Muster
dauert (es läuft im UI-Thread, bei jedem geänderten Tempo neu).

**Beispiel:** `asset/loop/instrument_demo.lvloop` — Drums, Akkorde der Synth Strings,
Bass, dazu nacheinander Piano, Guitar und Synth Violin; 100 BPM, 16 Takte.

---

## 4g. Effekte am Clip (Stufe 12 — Skizze gebilligt, Patrik S113; nicht gebaut)

Entscheid **E2 b**: jeder Clip im Loop-Panel trägt eigene Effekte, gleich ob
Drumkit oder Instrument. Die Skizze (zweite Fassung; die erste zeigte einen
Raum für den ganzen Loop und ist verworfen, §3.1):

**Loop-Panel:**

- **Markieren:** ein Klick markiert einen Clip, **Ctrl+Klick** nimmt einen
  dazu oder heraus, Ziehen auf freier Fläche spannt einen Rahmen auf.
  Markierte Clips tragen einen Rand.
- **Rechtsklick auf einen markierten Clip:** das Menü bekommt **Effects...**
  (zwischen Make new base and edit und Duplicate). Es öffnet das Fenster
  „Clip effects" für alle markierten Clips.
- **Marke „fx":** ein Clip, an dem ein Effekt eingeschaltet ist, zeigt sie
  rechts in seinem Block.
- **Clip-Zeile unten:** bei mehreren markierten Clips steht dort ihre Zahl
  und welche Effekte sie haben — bei verschiedenen Ständen „Effects: mixed".

**Fenster „Clip effects":**

- **Kopf:** wie viele Clips, welche (Basis und Takt), rechts **Peak**.
- **Distortion:** **Drive**, **Tone** (dunkler bis heller), **Mix**.
- **Echo:** **Time** als Notenwert (1/16, 1/8, 1/8 dotted, 1/4, 1/2 — folgt
  dem BPM des Loops), **Feedback** (wie viel jede Wiederholung an die nächste
  weitergibt), **Damping**, **Mix**.
- **Reverb:** **Size** (Größe des Raums), **Decay** (Nachklang in Sekunden),
  **Damping** (wie schnell die Höhen im Nachklang verschwinden), **Mix**.
- **Haken je Gruppe:** schaltet den Effekt für die markierten Clips ein oder
  aus.
- **Mix:** der Anteil des bearbeiteten Tons; bei 0 % klingt der Clip
  unverändert.
- **„mixed"** steht an einem Regler, wenn die markierten Clips dort
  verschiedene Werte haben; wer ihn bewegt, setzt den Wert für alle.
- **Unten:** die Zeile „Order: Distortion, Echo, Reverb"; **Copy**, **Paste**
  (die Einstellungen eines Clips auf andere übertragen), **Reset** (alles
  aus).

Die Namen sind Reverb, Echo und Distortion; „Delay" kommt nicht vor (in S111
wurde es als Echo gelesen, wo ein später Einsatz gemeint war).

**Mit der Skizze gebilligt (von mir gesetzt):**

- Die Reihenfolge ist fest: Distortion, dann Echo, dann Reverb. Autotune
  käme später davor.
- Die Effekte gehören zum **Clip**, nicht zur Basis. **Duplicate** nimmt sie
  mit; danach sind die zwei Clips in den Effekten unabhängig, im Muster
  weiter verbunden (L8 a).
- Echo und Hall klingen über das Ende des Clips hinaus aus.
- **Play pattern** im Editor spielt das Muster **ohne** Clip-Effekte — eine
  Basis kann mehrere Clips mit verschiedenen Effekten haben.
- Jede Änderung läuft über dasselbe Undo wie das Arrangement.
- Verschieben, Löschen und Duplicate gelten für alle markierten Clips
  zugleich; eine Kante ziehen bleibt bei einem Clip.
- Die Wertebereiche in der Skizze sind Platzhalter.

**Nicht drin:** freie Reihenfolge der Effekte; ein Effekt zweimal am selben
Clip; gespeicherte Effekt-Vorlagen; Effekte je Kanal oder je Drum-Spur.

**Folgen von E2 b** (Patrik mit der Skizze vorgelegt):

- „Kick trocken, Snare mit Hall" geht innerhalb eines Drumkit-Clips nicht:
  der Effekt trifft den ganzen Clip. Der Weg dahin sind zwei Muster in zwei
  Kanälen.
- Jeder gerade klingende Clip mit Effekt rechnet seinen eigenen Hall im
  Ton-Thread. **Nicht gemessen** — beim Bau zu messen und vorzulegen.
- **Distortion am Clip** verzerrt die Summe des Clips, bei einem Akkord
  reiben die Töne aneinander; **Drive** je Schicht im Instrument (E1 a)
  bleibt daneben und verzerrt je Ton.

**Vor dem Bau geklärt:** das Dateiformat (F2 a, §4) und wo gerechnet wird
(G1 b, §3).

### Mehrere Clips markieren (gebaut, 12c)

`loop/BarRuler` und, als reine Regeln, `loop/Editing.hpp` (`ClipPlace`,
`shiftClips`, `duplicateClips`, `deleteClips`). Gebaut wie die Skizze:
Klick, **Ctrl+Klick**, Rahmen auf freier Fläche; markierte Clips tragen den
Rand in der Markierfarbe; die Marke **fx** an jedem Clip mit eingeschaltetem
Effekt; die Clip-Zeile nennt bei mehreren ihre Zahl und wie viele davon
Effekte haben. **Effects...** im Menü fehlt noch (12d).

**Dazu von mir gesetzt, nicht entschieden:**

- **Gruppe ziehen:** alle markierten rücken um dieselben Takte und Kanäle,
  ihre Lage zueinander bleibt. Anders als ein einzelner Clip springt die
  Gruppe **nicht** an eine freie Kante: ist unter der Maus für einen von
  ihnen kein Platz, bleibt sie an der letzten Stelle stehen, an der Platz
  war. Der Versatz endet an Takt 1 und am ersten und letzten Kanal.
- **Duplicate** bei mehreren: die Gruppe als Ganzes, an die erste Stelle
  hinter ihr, an der alle Kopien Platz haben; markiert sind danach die
  Kopien. Die Effekte gehen mit, die Kopien bleiben verbunden.
- **Ein Klick** auf einen von mehreren markierten lässt beim Loslassen nur
  ihn markiert; wird stattdessen gezogen, zieht die Gruppe.
- **Mit Ctrl** kommt auch ein Rahmen zu den Marken dazu. **Ctrl+A** und
  **Select all clips** im Menü der freien Fläche markieren alle.
- **Der Rechtsklick** auf einen von mehreren markierten lässt die Marken
  stehen; das Menü nennt dann „Duplicate n clips" und „Delete n clips",
  **Edit base**, **Make new base and edit** und **Rename base...** sind grau
  — eine Basis gehört zu einem Clip.
- Ohne Auswahl sagt die Clip-Zeile, wie man mehrere markiert („Ctrl+click or
  drag a frame on empty space to select several clips").
- Ein Clip gilt im Programm als „derselbe" über Kanal und Starttakt
  (`ClipPlace`). Ändert eine Bearbeitung von außen die Lage markierter Clips
  (etwa **Bars** im Editor, das Clips nach hinten schiebt), fallen sie aus
  den Marken.

**Nicht drin:** Shift+Klick für einen Bereich; die Gruppe an den Kanten
gemeinsam verlängern; Kopieren und Einfügen über die Ablage.

Geprüft in `test_LoopArrangement.cpp` (ein Fall zu den Regeln, einer zur
Achse mit sieben Teilen); `LUMIVIZ_LOOP_MARKS_IMAGE=<datei.png>` legt ein
Bild der Achse mit zwei markierten Clips und einer Marke fx ab — angesehen.
**Nicht geprüft:** das Menü des Rechtsklicks (es öffnet ein Fenster); die
Clip-Zeile des Panels bei mehreren. **Im Programm nicht gesehen.**

### Das Fenster „Clip effects" (gebaut, 12d)

`loop/ClipEffectWindow.hpp`, ein Werkzeugfenster wie die Editoren. Geöffnet
über **Effects...** im Menü eines Clips (bei mehreren markierten „Effects of
n clips..."; `BarRuler::requestEffects`, `LoopPanel::openEffects`).
Gebaut wie die Skizze: Kopf mit Zahl, Clips (Basis und Takt) und Peak; die
drei Gruppen mit Haken und Reglern; „mixed"; unten die Reihenfolge, **Copy**,
**Paste**, **Reset**. Jede Änderung läuft als „Clip effects" über das Undo
des Panels und gilt beim Spielen ab dem nächsten Block.

**Dazu von mir gesetzt, nicht entschieden:**

- Das Fenster **folgt den Marken**, solange es offen ist: wer einen anderen
  Clip anklickt, sieht dessen Effekte. Ohne markierten Clip ist es gesperrt
  („No clip selected — Select one or more clips in the Loop panel").
- Ein Haken, der bei mehreren Clips „teils an" zeigt, schaltet beim Klick
  alle an.
- Ein Schieber meldet beim Loslassen; im Zug läuft nur seine Anzeige mit.
  Tasten, Mausrad und ein Klick in die Bahn melden sofort.
- Die Regler: Drive, Tone, Mix, Damping und Size in Prozent; Feedback bis
  90 %; Decay 0,2 bis 8,0 s in Zehnteln; **Time** als Auswahl (1/16, 1/8,
  1/8 dotted, 1/4, 1/2) mit den Millisekunden im Tempo des Loops daneben.
- **Copy** merkt die Effekte des **ersten** gezeigten Clips, nur für dieses
  Fenster und bis es geschlossen wird — nicht in der Ablage des Systems.
  **Reset** stellt alle drei Effekte der markierten Clips auf die Vorgabe
  (aus).
- Ein Regler wirkt auch, wenn sein Effekt aus ist: der Wert steht dann
  bereit, zu hören ist nichts.
- Größe und Lage des Fensters merkt die App nicht (wie bei den Editoren).

**Nicht drin:** Vorhören eines einzelnen Clips aus dem Fenster; die Effekte
eines einzelnen Clips in der Clip-Zeile des Panels (dort steht nur bei
mehreren, wie viele Effekte haben).

Geprüft in `test_LoopClipEffects.cpp` (ein Fall zum Fenster mit fünf Teilen,
einer zum Weg durchs Panel mit Undo); `LUMIVIZ_CLIP_EFFECTS_IMAGE=<datei.png>`
legt ein Bild des Fensters ab — angesehen. **Nicht geprüft:** das Menü des
Rechtsklicks selbst; das gezeigte Fenster (Fokus, Lage über dem Panel).
**Im Programm nicht gesehen und nicht gehört.**

### Die Rechenbausteine (gebaut, 12b Teil 1)

`loop/Effects.hpp`: `Distortion`, `EchoEffect`, `ReverbEffect` und die
`ClipEffectChain` eines Clips (Verzerrer, dann Echo, dann Hall). Sie kennen weder
den Loop noch die Engine; **im Klangerzeuger hängen sie noch nicht** — zu
hören ist nichts. `compute` und `clear` holen keinen Speicher und dürfen im
Ton-Thread laufen, `setUp` nicht. Dieselbe Eingabe ergibt dieselbe
Ausgabe, gleich in welchen Blöcken gerechnet wird (geprüft mit Blöcken von 1
bis 8167 Abtastwerten).

- **Verzerrer:** die Kennlinie von Drive je Schicht
  (`tanh(8·Drive·x) / tanh(8·Drive)`), danach ein Tiefpass für **Tone** (0 =
  800 Hz, 1 = 18 kHz). Leises wird lauter, eine Spitze bis 1 bleibt bis 1.
- **Echo:** eine Verzögerung je Seite, so lang wie der Notenwert im Tempo des
  Loops; jede Wiederholung um Feedback leiser; **Damping** legt einen Tiefpass
  in die Rückführung (0 = offen, 1 = 1 kHz).
- **Hall:** die Bauart von Freeverb (acht gedämpfte Kammfilter, vier
  Allpässe je Seite; gemeinfrei). **Decay** bestimmt die Rückführung jedes
  Kamms so, dass er nach dieser Zeit um 60 dB gefallen ist; **Size** streckt
  die Längen (0,6- bis 1,4-fach); **Damping** nimmt die Höhen im Nachklang.
- **Mix** blendet bei allen dreien zwischen unbearbeitet und bearbeitet: bei
  100 % ist nur der bearbeitete Ton zu hören, bei Echo und Hall also kein
  direkter mehr.
- `tailSeconds`: wie lange ein Clip nach seinem letzten Ton noch klingt
  — Decay, dazu beim Echo so viele Wiederholungen, bis sie um 60 dB gefallen
  sind.

**Von mir gesetzt, nicht entschieden:** die Bauart des Halls, die
Frequenzen hinter Tone und Damping, die Streckung hinter Size, und dass Mix
überblendet statt dazumischt. Alles nach Rechnung, **nichts gehört**.

**Gemessen** (S113, `test_LoopEffects.cpp`, Fall „Loop Effekte Messung": 5 s
Rauschen in Blöcken von 441 Abtastwerten, 44100 Hz, je drei Läufe, die
Taktprobe davor und danach ruhig bei rund 10 ms — der Rechner drosselte
nicht):

| Bauart | nur Hall | Verzerrer, Echo und Hall |
|---|---|---|
| Release-clang | 0,93 bis 0,97 ms je Sekunde Ton (rund 0,1 % eines Kerns) | 1,9 bis 2,4 ms (rund 0,2 %) |
| Testing-MSVC | 5,6 ms (rund 0,6 %) | 7,4 bis 7,8 ms (rund 0,8 %) |

Der Hall fällt in der eingestellten Zeit: bei Decay 2 s liegen zwischen zwei
Fenstern im Abstand von 2 s 59,9 bis 60,1 dB (Size 0, 0,5 und 1).
**Nicht gemessen:** ein Lauf, in dem der Rechner drosselt (auf ein Achtel
gerechnet wären es unter Release-clang rund 2 % je Clip — gerechnet, nicht
gemessen); mehrere Ketten zugleich; die Kette im Ton-Thread selbst;
Debug-MSVC.

### Die Ketten im Klangerzeuger (gebaut, 12b Teil 2)

Ein Clip mit Effekten ist jetzt zu hören — im Loop-Panel wie als Clip im
Composer (beide spielen über den Klangerzeuger). Einstellen lässt er sich
noch nur in der Datei; Beispiel: `asset/loop/effects_demo.lvloop`. (Seit
12d über das Fenster „Clip effects".)

- **Rechenkern** (`ComputeCore.hpp`): `plane` legt je Clip mit eingeschaltetem
  Effekt in einem Kanal, der an ist, einen **Bus** an (`Procedure::buses`: Kanal,
  Takt, Effekte); jeder Schlag nennt seinen Bus. `compute` schreibt mit
  `busOutputs` die Schläge eines solchen Clips unbearbeitet in dessen eigenen
  Block statt in die Summe — auch die Schnitt-Blende eines Schlags bleibt in
  seinem Bus. Ohne `busOutputs` rechnet `compute` wie bisher alles trocken in die
  Summe; der Kern bleibt ohne Gedächtnis.
- **Klangerzeuger:** ein Programm trägt das Gedächtnis seiner Effekte
  (`EffectState`: je Bus eine Kette und ein Block), angelegt mit dem
  Programm außerhalb des Ton-Threads. `render` rechnet in Stücken von
  höchstens 1024 Abtastwerten, schickt jeden Bus durch seine Kette und mischt
  ihn zur Summe. Ohne Clip mit Effekten läuft der Weg von vorher, auf den
  Wert gleich.
- **Verklungen:** kam in einen Bus so lange kein Ton, wie sein Nachklang
  dauert (`tailSeconds`), wird er nicht mehr gerechnet, bis wieder Ton
  kommt. Ein Clip kostet also nur, solange er klingt oder nachklingt.
- **Über das Clip-Ende und das Ende des Durchlaufs** klingt der Nachklang
  weiter: der Bus rechnet, solange etwas zu hören ist, gleich wo die Stelle
  steht. Ein Nachklang, der länger ist als ein Durchlauf, ist damit kein
  Sonderfall.
- **Sprung** (G1 b): weicht der Anfang eines Blocks um mehr als 200 ms
  (`kJumpMs`) von dem ab, was auf den letzten folgte, werden alle Ketten
  geleert. Play im Loop-Panel beginnt von vorn und ist ein solcher Sprung —
  ein Rest vom letzten Abspielen ist dann weg.
- **Neues Programm** (jede Änderung am Loop): der Ton-Thread übergibt je Clip,
  den es vorher schon gab — erkannt an Kanal und Takt —, das Gedächtnis an
  die neue Kette. Was passt, geht mit: ändert sich nur das Muster, Mix,
  Feedback, Decay oder Damping, reißt der Nachklang nicht ab. Ändert sich die
  Echo-Zeit oder das Tempo, beginnt das Echo leer; ändert sich Size, der Hall.
  Ein Clip, der verschoben wird, gilt als neuer Clip.
- **Freigeben:** das abgelöste Programm lässt der Ton-Thread nicht selbst
  los, er gibt es ab (`m_handedOver`); das nächste `setProgram` räumt es
  weg.

**Von mir gesetzt, nicht entschieden:** woran ein Clip wiedererkannt wird
(Kanal und Takt); dass ein verschobener Clip seinen Nachklang verliert; dass
ein Regler, der die Länge einer Verzögerung ändert (Echo-Zeit, Size, Tempo),
den Nachklang dieses Effekts abschneidet; dass ein Bus nach seinem Nachklang
(60 dB) hart aufhört; die Stückgröße 1024.

**Nicht gemessen:** die Last im Ton-Thread selbst und mit vielen Clips
zugleich (die Zahlen oben gelten je Kette, außerhalb); ob das Abschneiden
eines Nachklangs bei 60 dB oder bei einer Änderung von Size zu hören ist.
**Nicht geprüft:** der Weg über den Composer mit Effekten (derselbe
Klangerzeuger, aber kein eigener Fall); zwei Wechsel des Programms innerhalb
eines Blocks. **Nichts gehört** — auch `effects_demo.lvloop` ist nach
Rechnung gesetzt.

---

## 4h. Vorgemerkt (S113, nichts davon gebaut, noch ohne Skizze)

### Instrumente aus Samples (Stufe 11) — Idee, von Patrik nicht verworfen

Patrik: Instrumente sollen sich auch aus Samples erstellen lassen, „es muss
einfach die Tonlage richtig eingestellt werden können".

- Ein Sample ist eine weitere **Art von Schicht** im Instrument-Creator:
  neben Sine, Triangle, Saw, Square und Plucked string steht **Sample**. Es
  lässt sich so mit gerechneten Schichten mischen; Envelope, Filter und Drive
  gelten weiter.
- Für die Tonlage zwei Felder: **Root note** (welcher Ton die Aufnahme ist)
  und **Fine tune** in Cent. Eine Note spielt das Sample um den Abstand zur
  Root note schneller oder langsamer.
- Die Root note stellt man auf drei Wegen ein: **Detect** (das Programm misst
  den Grundton und schlägt vor, etwa „A3 +12 ct"; ohne klaren Ton sagt es
  das), **nach Gehör** (die Klaviatur spielt das Sample, ein Haken
  **Reference tone** legt einen Sinus derselben Note daneben), oder von Hand.
- Dazu **Start** (ab wo in der Datei) und **Loop** mit einem Bereich für
  gehaltene Töne — ein Sample wird bei hohen Noten kürzer.
- **Multisamples** (Patrik S113: gut notieren, bei Bedarf vorziehen): weiter
  als etwa eine Oktave von der Root note klingt ein Sample verfärbt. Abhilfe
  sind mehrere Samples je Tonbereich in einer Schicht. Im ersten Schritt
  nicht drin; **Tests an Sample-Instrumenten sollen zeigen, ob ein Sample
  über mehrere Oktaven trägt** — wenn nicht, werden Multisamples vorgezogen.
  Die „eine Oktave" ist eine Faustregel, nicht gemessen.

**Skizze gebilligt (Patrik, S115) — der Creator mit einer Sample-Schicht.**
Nichts davon ist gebaut. Der Creator bleibt, wie er ist; neu ist nur, was
eine Schicht der Art Sample braucht:

- In **Waveform** steht als sechster Eintrag **Sample**. In der Liste der
  Schichten heißt sie „1 Cello · Sample".
- Unter Waveform, nur bei Sample: **File** (Name der Datei und ihre Länge,
  „cello_a3.wav · 2.4 s") mit dem Knopf **File...**; **Root note** (Auswahl
  der Tonhöhe) mit dem Knopf **Detect**, darunter das Ergebnis „Detected: A3
  +12 ct" mit **Apply** — erst Apply übernimmt Note und Fine tune; ohne
  klaren Ton steht dort „No clear pitch found"; **Fine tune** in Cent;
  **Sample start** in Millisekunden; der Haken **Sustain loop** („repeat a
  part while the note is held") mit **Loop from** und **Loop to** in
  Sekunden.
- Bei einer Sample-Schicht ausgeblendet: Voices, Detune, Harmonics, Damping,
  Vibrato. Level, Transpose, Start offset, Envelope, Filter und Drive gelten
  weiter.
- Rechts oben zeigt das Bild statt „One cycle" die Aufnahme („The sample"):
  eine rote Marke für Sample start, ein blau hinterlegter Bereich für den
  Sustain loop; beide lassen sich im Bild ziehen und stehen zugleich als
  Regler in der Mitte. Darunter wie bisher die Hüllkurve einer Note, die
  Klaviatur und „Selected layer only".
- Neu unter der Klaviatur der Haken **Reference tone**: beim Anspielen
  erklingt ein Sinus derselben Note neben dem Sample, zum Stimmen nach Gehör.

**Namen, von Claude gesetzt und mit der Skizze gebilligt:** „Sustain loop"
statt „Loop" (Loop heißt im Programm das Panel und die Datei), „Sample
start" statt „Start" („Start offset" gibt es an der Schicht schon und meint
den späteren Einsatz).

**Entscheid S1 a (Patrik, S115) — wo eigene Samples liegen:** als
`<name>.wav` im Benutzerordner unter `samples`; eine Schicht oder eine
Drum-Spur nennt sie als `user:<name>` — dieselbe Regel wie bei den eigenen
Instrumenten (P2 a). Export und Import bekommen einen Bereich „Samples".
Eine Datei an freiem Ort bleibt möglich und steht beim Pfad. Verworfen: b
(das Sample liegt in einem Ordner beim Instrument — für Drum-Spuren gäbe es
keinen Ort), c (kein fester Ort, Save fragt nach der Datei).

**Entscheid S2 a (Patrik, S115) — eine über File... gewählte Datei:** ein
kleiner Dialog fragt „Copy the file to My samples (recommended)" oder „Use
it where it is"; die Kopie heißt `user:<name>`, bei einem vergebenen Namen
mit anderem Inhalt mit einer Zahl dahinter; ein Haken „Don't ask again"
merkt die Wahl, in den Settings zurückzustellen. Dasselbe gilt für „Sample
file..." im Drum-Editor (dort nachzuziehen). Verworfen: b (immer kopieren),
c (nie kopieren, wie heute bei den Drums).

**Idee Patrik (S115) — „Record sample":** ein Sample aufnehmen, in
Dauerschleife anhören und zuschneiden, bis es passt; gespeichert wird unter
`samples`. Auch für Drum-Spuren. Skizze gezeigt, **noch nicht gebilligt**:
ein Fenster „Record sample" mit **Input** (Auswahl des Eingangs) und Pegel,
**Record** und **Stop** („3.2 s recorded · up to 30 s"), dem Wellenbild mit
zwei Griffen für Anfang und Ende (das Graue fällt beim Speichern weg),
**Play** mit dem Haken **Repeat**, „Trimmed: 0.46 s to 2.33 s · 1.87 s",
den Haken **Trim silence at both ends** und **Normalize level**, **Name**,
darunter „File: My files · samples · table_knock.wav", **Cancel** und
**Save and use**. Geöffnet aus dem Creator (**Record...** neben File...)
und aus dem Drum-Editor (in der Klangliste einer Spur **Record sample...**,
dazu ein Eintrag **My samples** mit den eigenen). Befund dazu: Ton aufnehmen
kann das Programm heute nicht (nur die Kamera-Testaufnahme); dass BASS es
kann, ist hier nicht belegt — vor dem Bau ein Beleg-Test.

**Skizze „Record sample" gebilligt (Patrik, S115)** — das Fenster und der
Weg aus dem Creator. **Offen ist der Teil zum Drum-Editor:** Patrik fragt,
ob der Drum-Editor nicht dem Creator angepasst werden oder beide „gar eins
werden" sollen, „mit etwas unterschiedlichen Optionen". Vor 11c als
Entscheid mit Skizze vorzulegen; bis dahin wird am Drum-Editor nichts
gebaut.

Dazu festgehalten (S115, auf Patriks Frage, warum die Drums als gerechnete
WAV-Dateien entstanden und nicht in einem Creator): es lag an der
Reihenfolge — in S108 gab es noch nichts, das Töne rechnet, und L5 fragte
„rechnen oder beziehen", nicht „Datei oder Creator"; dass die Drums den
Klangerzeuger der Instrumente (S110) nutzen könnten, wurde danach nicht
vorgelegt. Im Kern sind Drum-Schlag und Ton schon dasselbe (ein vorab
gerechneter `Sound`). Dem Creator fehlen für das heutige Kit
(`asset/loop/kit/make_kit.py`): Rauschen (Snare, Hi-Hat, Clap, der Klick
der Kick), eine fallende Tonhöhe (Kick, Tom), Hochpass und Bandpass
(Hi-Hat, Clap). Die drei kurzen Schläge des Clap gingen ohne neuen Regler
als vier Schichten mit je eigener Hüllkurve und Start offset — das füllt
`kLayersMax`. **Drum-Ausbau, als Vorschlag, nichts davon in Arbeit:**
A — eine Drum-Spur kann ein Instrument nennen (bearbeitet im Creator);
B — Rauschen als Schwingung und eine fallende Tonhöhe; C — Hochpass und
Bandpass. Nicht bekannt: ob ein im Creator nachgebautes Kit klingt wie das
heutige, das Patrik in S108 für gut befand.

**Entscheid K1 a (Patrik, S115) — Drums und Creator, „gleich das ganze":**
eine Drum-Spur nennt einen Klang des Kits, ein eigenes Sample oder ein
Instrument; an jeder Spur macht **Edit sound...** aus dem, was sie spielt,
ein Instrument (ein Kit-Klang oder Sample wird ein eigenes Instrument mit
einer Sample-Schicht) und öffnet den Creator. Das Kit bleibt als WAV, alte
Loops lesen weiter. Dazu gehören — nicht als Möglichkeit für später, sondern
als Plan — die Stufen **11d** (Rauschen, fallende Tonhöhe), **11e**
(Hochpass, Bandpass) und **11f** (sechs gerechnete Drum-Instrumente neben
dem Kit, mit Hörprobe gegen das heutige). Verworfen: die drei Quellen ohne
Edit sound..., nur eigene Samples, und „ganz eins" (nur noch Instrumente,
das WAV-Kit ersetzt). Skizze der Klangliste gezeigt (Kit, My samples,
Instrument..., Sample file..., Record sample...; an einer Instrument-Spur
ein Knopf „…" mit Note, Length, Play, Browse..., Edit instrument...) —
**Skizze gebilligt (Patrik, S115).** Dafür noch zu lösen, nicht geprüft: eine
Sample-Schicht spielt halb so laut wie die Datei (L6 a), das Umwandeln muss
das ausgleichen; eine Sample-Schicht kann noch keinen Klang des Kits nennen
(`kit:<name>` käme als dritte Art dazu). Die `.lvloop` bekäme Fassung 4.

**Gebaut — 11f (S117): sechs gerechnete Drum-Instrumente neben dem Kit.**
`asset/loop/instruments/drum_kick`, `drum_tom`, `drum_snare`, `drum_clap`,
`drum_hat_closed`, `drum_hat_open` (`.lvinst` Fassung 6, Art `drums`),
geschrieben von `asset/loop/make_drums.py`; im Fenster Instruments stehen sie
unter **Drums** — der Kopf erscheint damit zum ersten Mal. Gebaut nur aus dem,
was eine Schicht des Creators kann; Vorbild sind die sechs Klänge des Kits.
**Alle sechs sind für die Note C2 gebaut** (was eine Drum-Spur der Art Drums
vorbelegt, K2 a): wohin der Schlag gehört, steht als Transpose in der Schicht,
weil der Filter der Tonhöhe folgt und bei C2 selbst nur bis 4,2 kHz reichte.
Eine andere Note verschiebt den ganzen Schlag. Aufbau: Kick — Sinus bei F#1,
fällt aus 22 Halbtönen in 80 ms, Drive 19 %, dazu ein Klick aus Rauschen;
Tom — Sinus bei A2, fällt aus 10 Halbtönen in 120 ms, Klick; Snare — Sinus bei
185 Hz, ein zweiter bei 165 Hz mit seinem zweiten Teilton (330 Hz), Rauschen
über 1,8 kHz; Clap — vier Schichten Rauschen durch einen Bandpass um 1,7 kHz,
je 10 ms später, die letzte klingt aus, Drive 40 % hebt den Pegel; Hi-Hats —
eine Schicht Rauschen über 5,8 kHz, Decay 70 und 450 ms. Die langen Schläge
tragen ein großes Release (bis 1 s), damit sie nach den 250 ms der Spur
ausklingen statt abzubrechen.
**Gegen das Kit gemessen, nicht gehört** (das Programm rechnet den Schlag bei
C2 und 250 ms, `.claude/handover/hoerproben_11f/vergleich.py` misst gegen
`asset/loop/kit/*.wav`; Hüllkurve: 1 = gleicher Verlauf; Bänder: Abstand der
Pegel in Drittel-Oktaven, mittel / größter):

| | Hüllkurve | Bänder | klingt (Kit / Instrument) |
|---|---|---|---|
| Kick | 0,91 | 4,9 / 15,2 dB | 439 / 360 ms |
| Tom | 0,94 | 0,6 / 1,3 dB | 315 / 308 ms |
| Snare | 1,00 | 1,6 / 13,6 dB | 182 / 163 ms |
| Clap | 0,97 | 4,7 / 12,5 dB | 200 / 186 ms |
| Hi-Hat Closed | 1,00 | 3,6 / 6,1 dB | 50 / 56 ms |
| Hi-Hat Open | 1,00 | 3,3 / 6,0 dB | 398 / 387 ms |

**Stand S118 (Stufe 16e): Kick und Clap sind mit der Reihe einer Schicht neu
gebaut** — Aufbau und die neuen Zahlen neben diesen stehen in §4j. Was hier
zu Kick und Clap steht, ist der Stand von S117.

Die Werte sind aus Reihen gewählt (Kick 18, Tom 18, Snare 6, Clap 54, Hi-Hats
21 Varianten), nach diesen Zahlen. **Leiser als das Kit:** die Spitze eines
Schlags liegt bei 0,42 bis 0,58, die eines Kit-Klangs bei 0,9 — eine Schicht
bei vollem Level kommt nicht höher. **Anders als das Kit, weil eine Schicht es
nicht kann:** der Kick klingt kürzer und ist in den Bändern am weitesten weg;
der Clap hat einen Filter statt zwei; die Hi-Hats sind Rauschen allein, ohne
die sechs Rechtecke (deren Frequenzen liegen von C2 aus außerhalb von
Transpose); der Klick dauert 10 ms statt 3,6. Ob dafür die drei vorgemerkten
Bausteine nötig sind (Drive hinter der Hüllkurve, zwei Filter, die
Hi-Hat-Schwingung), hängt weiter an Patriks Ohr — Hörproben unter
`.claude/handover/hoerproben_11f/` (`vergleich_<klang>.wav`: zweimal das Kit,
zweimal das Instrument, auf dieselbe Spitze gebracht). Von Claude gesetzt,
nicht entschieden: Namen (`drum_…`) und Titel (Kick, Tom, Snare, Clap, Hi-Hat
Closed, Hi-Hat Open), alle für C2, Snare mit Level 60 % (sonst fast doppelt so
laut wie die anderen), die Beschreibungen. Die mitgelieferten Loops spielen
weiter das Kit. `instrument_catalog.py` lässt einer Datei jetzt ihre Fassung,
wenn sie über 3 liegt. Im Programm nicht gesehen und nicht gehört.

**Entscheid K2 a (Patrik, S115) — Note und Länge einer Instrument-Spur:**
jede solche Spur trägt **Note** und **Length** in Millisekunden; vorbelegt
die Note nach der Art des Instruments (Bass C2, sonst C4) und die Länge mit
250 ms; Edit sound... stellt die Note auf den Root note der Schicht und die
Länge auf die der Aufnahme. Ein Schlag klingt bei jedem Tempo gleich.
Verworfen: b (Länge in Schritten), c (keine Länge, der Klang spielt aus).

**Rechenversuch (S115, auf Patriks Frage: lassen sich alle Klänge des Kits
im Creator bauen?)** — ein Modell in Python, nicht der Code des Programms
(lokal: `.claude/handover/hoerproben_drumkit/kit_aus_creator.py`, daneben
die Hörproben). Jeder Klang aus `make_kit.py` wurde aus Schichten
nachgebaut, wie der Creator sie heute hat, dazu Rauschen, fallende Tonhöhe,
Hochpass und Bandpass. Verglichen sind die Hüllkurve (Korrelation) und der
Pegel in 27 Drittel-Oktaven (Abstand in dB); zur Einordnung: die Snare gegen
sich selbst mit anderem Rauschen ergibt 0,997 und 0,4 dB.

| Klang | Aufbau | Hüllkurve | Bänder, mittel / größter Abstand |
|---|---|---|---|
| tom | Sinus mit fallender Tonhöhe, Rauschen als Klick | 1,000 | 0,0 / 0,0 dB |
| snare | zwei Sinus (F#3 und Transpose +10), Rauschen mit Hochpass | 1,000 | 0,0 / 0,6 dB |
| kick | wie tom, mit Drive | 0,990 | 5,6 / 15,2 dB |
| kick, Drive hinter der Hüllkurve | gibt es nicht | 0,998 | 0,6 / 1,5 dB |
| clap | vier Schichten Rauschen mit Bandpass, je später einsetzend | 0,998 | 6,9 / 29,0 dB |
| clap, Hochpass und Bandpass hintereinander | gibt es nicht | 0,999 | 0,0 / 0,0 dB |
| hat, nur Rauschen mit Hochpass | eine Schicht | 0,996 | 4,2 / 10,1 dB (offen 3,7 / 9,0) |
| hat, drei Rechtecke und Rauschen | vier Schichten | 0,998 | 4,3 / 13,2 dB (offen 4,0 / 11,2) |
| hat, sechs Rechtecke in einer Schicht | gibt es nicht | 0,999 | 0,1 / 0,2 dB |

(Die Hüllkurve der Kick ist in Stücken von 25 ms gemessen; in Stücken von
2 ms ergibt sie 0,82 bis 0,87 — ein Stück ist dann kürzer als eine
Schwingung von 45 Hz, und der Wert folgt der Phase.)
**Ergebnis:** Tom und Snare gehen mit 11d und 11e vollständig. Für die
übrigen drei fehlt je ein Baustein, der in 11d und 11e nicht vorgesehen
war: **Drive hinter der Hüllkurve** (Kick — der Verzerrer des Creators
wirkt vor der Hüllkurve und lässt deshalb nicht mit dem Ton nach), **zwei
Filter hintereinander** (Clap — ohne den Hochpass vor dem Bandpass sind die
Tiefen bis 29 dB zu laut), **sechs unharmonische Rechtecke in einer
Schicht** oder mehr als vier Schichten (Hi-Hats). Dazu Kleineres: die Kick
endet bei 45 Hz, zwischen zwei Halbtönen (46,2 Hz im Nachbau); die Regler
Decay und Attack stehen in Schritten von 10 ms bzw. 1 ms, ein Klick von
3,6 ms oder ein Schlag von 12 ms lässt sich in der Datei, aber nicht am
Regler stellen. **Nicht bekannt:** wie die Abstände klingen — die Zahlen
sagen, wo es abweicht, nicht ob es stört; dafür sind die Hörproben da.

**Entscheid K3 a (Patrik, S115) — eine neunte Art „Drums":** das Fenster
Instruments und der Creator bekommen die Art **Drums**, zwischen Percussion
und Unusual; Edit sound... legt neue Instrumente mit dieser Art an; öffnet
eine Drum-Spur das Fenster, steht es auf Drums, die anderen Arten bleiben
wählbar; Preview note für Drums ist C2. Verworfen: b (unter Percussion),
c (keine eigene Art).

**Vorgemerkt (Patrik, S115: „kann man das, was als fehlt gelistet ist, noch
hinzufügen? vielleicht später?") — drei Bausteine über 11d und 11e hinaus,
entschieden wird nach den Hörproben:**
- **Ein zweiter Filter je Schicht**, hinter dem ersten (für den Clap:
  Hochpass, dann Bandpass). Patrik: eine Kaskade von Filtern oder Effekten
  wäre ein Add-on. Gemeint ist ein Filter in der Schicht des Instruments —
  nicht die Effekte am Clip (Distortion, Echo, Reverb, Stufe 12), die den
  fertigen Clip bearbeiten.
- **Drive hinter der Hüllkurve** als Wahl neben dem heutigen Drive davor
  (für die Kick: der Verzerrer lässt dann mit dem Ton nach).
- **Eine Schwingung aus sechs Rechtecken in unharmonischem Abstand** (für
  die Hi-Hats) — verwandt mit den Harmonics des Sinus, aber mit festen,
  nicht ganzzahligen Verhältnissen, deshalb ohne klare Tonhöhe, metallisch.

**Wunsch Patrik (S115) — die Kaskade als Kette, „in einer Art Node-Editor",
auch für die Effekte:** nicht zwei feste Plätze für Filter, sondern eine
Folge von Bausteinen, die sich hinzufügen, entfernen und umordnen lassen —
je Schicht im Creator, und ebenso für die Effekte am Clip (heute drei feste
in fester Reihenfolge). Vorgemerkt als eigene Stufe, Vorlage mit Skizze
nach 11c. Dazu festgehalten: innerhalb einer Schicht läuft der Ton heute
durch feste Stationen — Schwingung, Filter, Drive, Hüllkurve, Level
(`computeOscillation`); die Schichten selbst haben keine klangliche
Reihenfolge, sie werden addiert. Mit einer Kette je Schicht wären zwei der
drei fehlenden Bausteine von selbst da: ein zweiter Filter ist ein weiterer
Baustein, „Drive hinter der Hüllkurve" heißt, Drive ans Ende zu ziehen.
Nicht geprüft: was vom Unterbau der Effect Chain der Visuals sich für Ton
wiederverwenden lässt.

**Gebaut — 11c, Schritt 1 (S115), der Kern ohne Fenster:** die `Track`
trägt neben `sound` jetzt `instrument`, `hoehe` (Note) und `durationMs`
(Length, 1 bis 30000, vorbelegt 250); `Track::isPlaying()` nennt, was der
Rechenkern für sie spielt — den Klang oder den Ton ihres Instruments
(`inst:<Instrument>:<Note>:<Länge>`, derselbe Weg wie eine Note eines
Instrument-Musters). `sound` kann ein eigenes Sample nennen (`user:<name>`,
`isOwnSound`); `soundFile` findet seine Datei. **`.lvloop` in
Fassung 4:** `sound` wie bisher (ein eigenes Sample steht da, wie es heißt,
nicht als Pfad), bei einer Instrument-Spur dazu `instrument` (eine Datei
relativ zum Loop, wenn sie darunter liegt), `note`, `length` — `sound`
bleibt daneben stehen, sodass ein älteres Programm den Klang spielt.
Fassung 2 und 3 lesen weiter. Im Bericht: „Sample not found: user:…",
„File not found: …" für die Datei eines Instruments. Eine Sample-Schicht
kann einen Klang des Kits nennen (`kit:kick`, `sampleFile`). Die Art
**Drums** steht als neunte zwischen Percussion und Unusual, ihre Preview
note ist C2.
**GEÄNDERT gegenüber 11a:** eine Sample-Schicht spielt die Aufnahme so
laut, wie sie ist — nicht mehr halb so laut wie gerechnete Schichten. Bei
der Note ihres Grundtons, voll gehalten und so lang wie die Aufnahme,
ergibt sie dieselben Werte wie die Datei (im Test Abtastwert für
Abtastwert). Das ist die Voraussetzung dafür, dass eine Spur nach „Edit
sound..." klingt wie vorher. Folge: ein Instrument mit einer Sample-Schicht
ist doppelt so laut wie nach 11a; mit weiteren Schichten kann die Summe
über 1 gehen — dafür gibt es Level.
Von Claude gesetzt, nicht entschieden: die Änderung der Lautstärke oben;
`sound` bleibt an einer Instrument-Spur stehen; jede `.lvloop` wird als
Fassung 4 geschrieben; die Grenzen von Length. Nicht gebaut: alles im
Drum-Editor (er zeigt und stellt weiter nur `sound`), Edit sound...,
das Fenster Instruments aus einer Drum-Spur. Nicht geprüft: eine echte
Datei des Kits durch eine Sample-Schicht bei einer anderen Abtastrate als
48000 Hz (dort wird geradlinig umgerechnet, die Werte sind dann nicht
dieselben wie beim direkten Dekodieren). Im Programm ist nur die Art Drums
zu sehen: in der Liste Type des Creators.

**Gebaut — 11c, Schritt 2 (S116), der Drum-Editor:** die Auswahl **Sound**
einer Spur ist jetzt die Klangliste der gebilligten Skizze. Von oben nach
unten: die Überschrift **Kit** mit den Klängen des Kits; **My samples** mit
den eigenen Samples (nur wenn es welche gibt; ein genanntes, das fehlt, steht
als „<name> (not found)" da); **File** mit der Tondatei an freiem Ort, wenn
die Spur eine nennt; nach einer Trennlinie die drei Wege **Instrument...**,
**Sample file...**, **Record sample...**. Die Überschriften sind grau und
lassen sich nicht wählen. Spielt die Spur ein Instrument, steht ganz oben
sein Titel (wie im Instrument-Editor, etwa „Slap Bass" oder „Mein Schlag (My
files)"), und er ist gewählt.
- **Instrument...** öffnet das Fenster Instruments für diese Spur; die Zeile
  dort heißt „For track: <Spur> (<Muster>)". **Use** setzt das Instrument in
  die Spur: die Note nach seiner Art (Bass und Drums C2, sonst C4), Length
  250 ms (K2 a). Hatte die Spur schon ein Instrument, bleiben Note und Length.
- **Sample file...** fragt nach einer Tondatei und dann wie der Creator, ob
  sie kopiert wird oder am Ort bleibt (S2 a; dieselbe gemerkte Wahl). Die
  Frage steht jetzt einmal in `loop/SamplePrompt`, Creator und Drum-Editor
  stellen sie beide.
- **Record sample...** öffnet das Fenster Record sample; **Save and use**
  setzt die Aufnahme als Klang der Spur.
- Wer einen Klang aus der Liste wählt, nimmt der Spur ihr Instrument: sie
  spielt wieder den Klang, Note und Length stehen auf ihrer Vorgabe.
- **Der Knopf „…"** steht nur an einer Spur, die ein Instrument spielt (sein
  Platz bleibt sonst frei, damit die Regler in einer Flucht stehen). Er
  öffnet ein kleines Feld unter sich: oben „<Spur> plays <Instrument>",
  darunter **Note** (C1 bis C7), **Length** (1 bis 30000 ms, in Schritten von
  10) und **Play**, darunter **Browse...** (das Fenster Instruments) und
  **Edit instrument...** (der Creator; was er speichert, nennt die Spur
  danach — wenn sie dann noch ein Instrument spielt). Ein Klick daneben
  schließt das Feld.
- **Play** spielt einen Schlag der Spur: das Panel baut ein Muster aus dieser
  einen Spur mit einem Schlag am Anfang (`LoopPanel::playTrack`), mit ihrer
  Lautstärke und ihrem Panorama, so lang, dass es nicht von vorn beginnt,
  bevor der Ton verklungen ist. Spielt der Loop, bleibt Play stumm.
- Der Drum-Editor hat sein eigenes Fenster Instruments, seinen eigenen
  Creator und sein eigenes Fenster Record sample — wie der Instrument-Editor
  die seinen. Favorites und Recently used liest ein Fenster Instruments
  deshalb bei jedem Öffnen neu aus den Einstellungen.
- Fällt eine Spur weg (auch durch Undo), gelten die offenen Fenster keiner
  Spur mehr: Use im Fenster Instruments ist grau, das Feld schließt.
Von Claude gesetzt, nicht entschieden: das Feld hinter „…" als Feld, das sich
bei einem Klick daneben schließt (die Skizze nannte nur den Knopf und seinen
Inhalt); die Überschrift **File**; „(not found)"; Note im Feld nur C1 bis C7
(die Datei erlaubt 0 bis 127 — eine Note von außerhalb steht da, wie sie ist);
ein anderes Instrument lässt Note und Length stehen; die Spalte Sound ist
124 statt 100 Punkte breit, das Fenster entsprechend breiter; die Wörter für
Undo („Change sound", „Change note", „Change length"). Nicht gebaut: **Edit
sound...** und das Fenster Instruments, das sich aus einer Drum-Spur auf
Drums stellt (Schritt 3). Nicht geprüft: alles im Programm — die Liste, das
Feld, die drei Fenster aus dem Drum-Editor und das Anspielen sind nur in
Tests ohne Fenster und gegen die Engine aus Pappe gelaufen.

**Gebaut — 11c, Schritt 3 (S116), Edit sound... und Instruments auf Drums;
11c ist damit gebaut:**
- **Edit sound...** steht im Menü des Rechtsklicks auf eine Spur, über
  Rename track... und Remove track; grau, wenn die Spur nichts spielt. Der
  Hinweis darauf steht im Tooltip der Auswahl Sound.
- Spielt die Spur einen Klang des Kits, ein eigenes Sample oder eine
  Tondatei, öffnet sich der Creator mit einem **neuen Instrument**
  (`DrumEditor::instrumentFromSound`): der Titel aus dem Namen des Klangs
  („table_knock" wird „Table knock"), die Art Drums (K3 a), eine
  Sample-Schicht mit dieser Aufnahme — Root note C4, Attack 0, Sustain 100 %,
  sodass sie klingt wie die Datei. **Am Loop ändert sich nichts**, bis der
  Creator speichert. Save fragt nach dem Namen und schlägt den Titel vor
  (ohne Zahl dahinter — es gibt keine Vorlage, die so heißt).
- Beim ersten Save wird die Spur zur Instrument-Spur: **Note** steht auf dem
  Root note der Sample-Schicht, **Length** auf der Länge der Aufnahme ab
  Sample start, aufgerundet auf Millisekunden (K2 a). Der Klang bleibt
  daneben stehen. Für Undo heißt der Schritt „Edit sound". Spielt die Spur
  beim Save etwas anderes als beim Edit sound... (inzwischen umgestellt),
  bleibt sie dabei — das Instrument ist trotzdem gespeichert.
- An einer Spur, die schon ein Instrument spielt, ist Edit sound... dasselbe
  wie Edit instrument....
- **Instruments aus einer Drum-Spur:** spielt die Spur noch kein Instrument,
  stellt sich das Fenster auf **Drums** — der Kopf klappt auf und steht oben
  im Baum (`InstrumentPalette::showKind`), die anderen Arten bleiben, wo sie
  sind. **Bis S116 war davon nichts zu sehen** (kein mitgeliefertes
  Instrument unter Drums, ein Kopf ohne Einträge fehlt im Baum); **seit 11f
  (S117) stehen dort sechs.** Eigene Instrumente — auch die aus Edit
  sound... — stehen weiter nur unter My files (so gesetzt in S114).
Von Claude gesetzt, nicht entschieden: der Ort von Edit sound... (das Menü
des Rechtsklicks — die Skizze der Klangliste nannte ihn nicht); der Titel des
neuen Instruments; Length aus der Länge ab Sample start, ohne Fine tune zu
rechnen; fehlt der Schicht beim Save die Aufnahme, gelten 250 ms; hat das
Instrument beim Save keine Sample-Schicht mehr, gelten C4 und 250 ms.
Nicht geprüft: alles im Programm; eine echte Aufnahme durch Edit sound...
gegen die Datei gehört (im Test steht nur, was die Spur danach nennt — dass
eine solche Schicht Abtastwert für Abtastwert die Datei ergibt, belegt
`test_LoopDrumSources` aus Schritt 1); ein Klang des Kits bei einer anderen
Abtastrate als 48000 Hz.

**Stufe 11d — Rauschen und Pitch sweep (S116).** Skizze gezeigt und
**gebilligt (Patrik, S116)**: die mittlere Spalte des Creators, zweimal.
Links eine Sinus-Schicht „a kick body": in der Gruppe Oscillator unter
Waveform, Voices und Detune zwei neue Zeilen — ein Regler für den Weg der
Tonhöhe (in der Skizze „Pitch drop", +22 st) und einer für seine Zeit („Drop
time", 105 ms), darunter die Obertöne und die Hüllkurve mit Decay 480 ms und
Sustain 0. Rechts eine Schicht „the click": in Waveform der neue Eintrag
**Noise** vor Sine, Triangle, Saw, Square, Plucked string, Sample; darunter
der Satz, dass Rauschen keine Tonhöhe hat und Voices, Detune, der neue
Regler, Harmonics und Vibrato fehlen; dann Hüllkurve (Decay 10 ms) und
Filter mit Drive. Das Bild oben rechts heißt bei Noise „Noise" und zeigt ein
kurzes Stück.
**Entscheid N1 (Patrik, S116) — beide Richtungen, gleich:** die Note darf
über ihrer Tonhöhe beginnen und fallen oder darunter beginnen und steigen.
Vorgelegt war a (nur fallend, „Pitch drop", 0 bis +48 st) und b (beide,
−24 bis +48 st); Patrik erst a mit dem Kern für beide Richtungen, dann auf
seine Frage „warum nicht gleich" b. Zum Namen (Patrik: „negativer drop wäre
ja kein drop"): die Zeile heißt **Pitch sweep**, die zweite **Sweep time**;
der Wert zeigt die Richtung als Pfeil („↓ 22 st" fällt, „↑ 12 st" steigt,
„off") — von Claude gesetzt, nachdem „falls 22 st" für die Spalte der Werte
zu breit war (im Bild aus dem Test gesehen).
**Entscheid N2 a (Patrik, S116) — auch für eine Sample-Schicht:** die
Aufnahme läuft am Anfang entsprechend schneller oder langsamer. Verworfen:
b (nur gerechnete Schwingungen). Plucked string und Noise kennen den Regler
nicht.
**Gebaut — 11d (S116):**
- **Modell:** `Oscillation::WhiteNoise`; an jeder Schicht `pitchStartHt`
  (−24 bis +48 Halbtöne, 0 = aus) und `pitchTimeMs` (0 bis 2000,
  vorbelegt 100).
- **Rechnen:** der Weg ist linear in der Frequenz, wie der Gleitton des Kits
  (`make_kit.py`): `f = ziel + (start − ziel) · e^(−t/τ)`, τ ein Drittel der
  Zeit — nach Sweep time fehlt noch ein Zwanzigstel des Wegs, dieselbe Regel
  wie bei Decay. Für Sinus, Dreieck, Säge, Rechteck (`computeOscillation`; die
  Tafel trägt nur Teiltöne, die auch am höchsten Punkt unter der halben
  Abtastrate bleiben — eine Säge mit großem Weg ist deshalb auch nach der
  Ankunft etwas dumpfer) und für Sample (`computeSample`: der Schritt durch
  die Aufnahme folgt demselben Verlauf; sie ist dadurch früher oder später
  zu Ende). Der Filter folgt weiter der Note, nicht dem Weg.
- **Rauschen** (`computeWhiteNoise`): gleichverteilt, aus dem Zählwerk des Kits
  mit fester Saat — bei jeder Note dieselbe Folge, derselbe Ton ergibt
  dieselben Werte; zwei Rauschen-Schichten tragen dieselbe Folge (wie die
  vier Schläge des Clap im Kit). Halb ausgesteuert wie jede gerechnete
  Schwingung; danach Filter, Drive, Hüllkurve, Level. Die Note (mit
  Transpose) bewegt nur den Filter.
- **Datei:** `.lvinst` in **Fassung 5** — `waveform: noise`, an jeder
  Schicht `pitchStart` und `pitchTime`. Fassung 1 bis 4 lesen weiter (ohne
  die Felder: kein Weg). Die 49 mitgelieferten bleiben, wie sie sind
  (Fassung 3).
- **Creator:** in Waveform **Noise** zwischen Square und Plucked string;
  unter Detune **Pitch sweep** (−24 bis +48 st) und **Sweep time** (0 bis
  500 ms in Schritten von 5; grau bei „off"). Bei einer Sample-Schicht stehen
  die beiden unter Loop to (N2 nannte „unter Fine tune" — die Zeilen stehen
  für alle Schwingungen an einer Stelle des Gitters). Bei Noise fehlen
  Voices, Detune, Pitch sweep, Sweep time, Harmonics, Vibrato. Das Bild
  „One cycle" heißt bei Noise „Noise"; die Bilder zeigen eine Schicht ohne
  Pitch sweep (den Ton, auf dem die Note ankommt).
Von Claude gesetzt, nicht entschieden: der Verlauf (linear in der Frequenz,
Zeit = 3 τ); die Vorgabe 100 ms; die Saat und dass alle Rauschen-Schichten
dieselbe Folge tragen; der Platz von Noise in der Liste; jede `.lvinst` wird
als Fassung 5 geschrieben; die Pfeile im Wert. Beim Aufräumen: drei
Warnungen von clang im Creator behoben (eine neue, zwei alte — `this` in
einer Lambda, die es nicht braucht).
Nicht angefasst: Decay bleibt bei Schritten von 10 ms — der Klick der Kick
(3,6 ms im Kit) lässt sich am Regler nicht genau stellen, nur in der Datei.
**Hörproben** (lokal, `.claude/handover/hoerproben_11d/`, aus dem Test mit
`LUMIVIZ_11D_WAV`): eine Kick (Sinus, ↓ 22 st in 105 ms, dazu Rauschen als
Klick), dieselbe mit Drive, ein Tom (↓ 10 st in 120 ms), ein steigender Ton
(Säge, ↑ 24 st), Rauschen allein. Gerechnet, **nicht gehört**.
Nicht geprüft: alles im Programm; ob die Kick aus dem Creator klingt wie die
des Kits (der Rechenversuch aus S115 war ein Modell in Python — verglichen
gegen den Rechenkern ist hier nichts); das Fenster ist mit einer
Sinus-Schicht zwei Zeilen höher geworden (im Bild aus dem Test bei 150 %
rund 1400 Bildpunkte hoch, zuvor rund 1325) — ob es auf Patriks Bildschirm
passt, ist nicht gesehen.

**Stufe 11e — Hochpass, Bandpass, Resonanz (S116).** Skizze gezeigt und
**gebilligt (Patrik, S116)**: die Gruppe Filter des Creators, zweimal. Links
„a layer as today": oben neu die Auswahl **Type** (Low-pass, High-pass,
Band-pass), darunter wie bisher Cutoff (× 6.0), Envelope, Drive; dazu der
Satz, dass Low-pass der Filter von heute ist und jedes vorhandene Instrument
sich damit öffnet. Rechts „a noise layer — a clap": Type Band-pass, Cutoff
× 4.6, darunter ein weiterer Regler für die Breite (in der Skizze „Width",
60 %), dann Envelope und Drive.
**Entscheid H1 b (Patrik, S116) — Resonance an allen drei Arten:** unter
Cutoff steht bei jeder Art **Resonance**; beim Bandpass bestimmt sie die
Breite (mehr = schmaler). Bei 0 ist der Tiefpass der von früher. Vorgelegt
und verworfen: a (nur „Width" am Bandpass; meine Empfehlung, wegen der Höhe
des Fensters). Patrik dazu: die Gruppen lassen sich ja einklappen — siehe
unten —, und während des Baus: „tiefpass und resonanz jetzt".
**Gebaut — 11e (S116):**
- **Modell:** an jeder Schicht `filterKind` (Tiefpass, Hochpass, Bandpass)
  und `filterResonanz` (0 bis 1).
- **Rechnen** (`Filter` in `Instrument.cpp`, je Seite des Tons einer): ein
  Tiefpass ohne Resonanz ist der Filter bis 11d, unverändert — zwei Stufen
  erster Ordnung, dieselben Werte wie zuvor (im Test nachgerechnet). Alles
  andere rechnet ein Biquad mit den Formeln des Kits (`make_kit.py`):
  Hochpass, Bandpass mit gleichbleibender Spitze, Tiefpass mit Resonanz. Die
  Güte wächst von 0,707 (Resonance 0) auf rund 11 (100 %); bei Tiefpass und
  Hochpass wird der Ton dabei leiser gestellt (um die Wurzel des Zuwachses),
  damit die Spitze an der Grenze nicht davonläuft — bei 100 % ist sie rund
  2,8-fach, der Rest ein Viertel so laut. Für Schwingungen, Noise und Sample;
  die Saite hat keinen Filter. Cutoff und Envelope wie bisher (Vielfache der
  Note); Cutoff auf „open" heißt: kein Filter, gleich welcher Art.
- **Datei:** `.lvinst` in **Fassung 6** — je Schicht `filterType`
  (`lowpass`, `highpass`, `bandpass`; unbekannt gilt als Tiefpass) und
  `filterResonance`. Fassung 1 bis 5 lesen weiter.
- **Creator:** in der Gruppe Filter oben **Type**, unter Cutoff
  **Resonance** (0 bis 100 %); beide grau, solange Cutoff auf „open" steht,
  und weg bei Plucked string.
Von Claude gesetzt, nicht entschieden: der Bereich der Güte und das
Leiserstellen; ein Regler in Prozent statt einer Güte; „unbekannt gilt als
Tiefpass"; jede `.lvinst` wird als Fassung 6 geschrieben. **Der Haken an
H1 b, wie vorgelegt:** zwischen Resonance 0 und 1 % wechselt der Tiefpass
die Rechnung — an der Grenze lässt er dann 0,71 statt der Hälfte durch (im
Test gemessen). Es bleibt bei einem Filter je Schicht; Hochpass und Bandpass
hintereinander (der Clap des Kits) gehören zur vorgemerkten Kette.
**Hörproben** (lokal, `.claude/handover/hoerproben_11e/`, aus dem Test mit
`LUMIVIZ_11E_WAV`): Snare (zwei Sinus und Rauschen durch den Hochpass), Clap
(vier Schichten Rauschen durch den Bandpass), Hi-Hat zu und offen (Rauschen
durch den Hochpass), ein Bass mit Säge, Tiefpass, 70 % Resonanz und
Filter-Hüllkurve, derselbe ohne Resonanz. Gerechnet, **nicht gehört**.

**Gruppen ein- und ausklappen (Wunsch Patrik, S116; gebaut mit 11e):** die
Überschriften Oscillator, Envelope, Filter und Vibrato sind Knöpfe mit einem
Pfeil; ein Klick klappt die Zeilen der Gruppe ein (Pfeil nach rechts) und
wieder aus (Pfeil nach unten). Die Stellung merkt das Programm
(`loop/creatorFolded/<gruppe>`); sie gilt für jede Schicht und jedes
Instrument, nicht je Schicht. Was die Schwingung nicht kennt, bleibt auch in
einer offenen Gruppe weg. Ohne Skizze gebaut, nach Patriks Beschreibung; im
Bild aus dem Test gesehen. Von Claude gesetzt: eine Stellung für alle
Schichten; die Zeilen über Oscillator (Name, Level, Transpose, Start offset)
gehören zu keiner Gruppe und bleiben immer stehen; das Fenster wird beim
Einklappen nicht von selbst kleiner. In den Tests wird die Stellung weder
gelesen noch gemerkt (`InstrumentCreator::setRememberGroups`).
**Befund Patrik (S116, im Programm gesehen) — behoben:** mit jeder
aufgeklappten Gruppe wuchs der Creator, bis über die Höhe des Bildschirms.
Ursache: die Spalte der Regler bestimmte die Mindesthöhe des Fensters. Die
Regler der Schicht stehen jetzt in einem **Feld, das rollt**
(`creatorLayerScroll`): das Fenster behält seine Größe, gleich was auf- oder
zugeklappt ist; passt nicht alles hinein, erscheint rechts der Rollbalken.
Das Feld behält dabei die Höhe, die seine Zeilen brauchen — beim ersten
Anlauf drückte das Fenster die Zeilen zusammen, statt zu rollen (im Bild aus
dem Test gesehen und nachgestellt). Das **Mausrad** über einem Regler oder
einer Auswahl im Feld rollt das Feld und verstellt nichts mehr (von Claude
gesetzt: sonst verstellte man beim Rollen den Regler unter dem Zeiger).
Nicht geprüft: das Rollen mit dem Mausrad im Programm (der Test belegt nur,
dass der Regler das Rad nicht nimmt).

**Repeat note im Creator (Wunsch Patrik, S116; gebaut):** unter der
Klaviatur der Haken **Repeat note** und daneben die Auswahl **every beat /
every 2 / 4 / 8 / 16 beats** (vorbelegt 2). Mit dem Haken spielt der zuletzt
angeklickte Ton (anfangs C4) immer wieder, mit den Einstellungen, wie sie
gerade stehen — was ein Regler ändert, ist beim nächsten Ton zu hören. Ein
Klick auf eine Taste wechselt die Tonhöhe und spielt sie sofort; die Taste
ist auf der Klaviatur **hervorgehoben, solange Repeat läuft**, sonst nicht.
Die Dauer (Patrik während des Baus: „vielleicht sollte da auch eine Dauer
einstellbar sein, bei delay usw will man etwas mehr hören"): der Abstand
zählt in Schlägen im Tempo des Loops (der Editor nennt es dem Creator), nie
dichter als 250 ms — und **so lang darf der Ton klingen**: das Anspielen
hält dann nicht 600 ms nach dem Ende der Note, sondern erst, wenn der
nächste Ton kommt (`tonLangVerlangt`, `LoopPanel::playInstrumentTone` mit
`soundingMs`; das Muster des Anspielens ist so lang, dass es nicht vorher von
vorn beginnt). Die Note selbst bleibt einen Schlag lang. Es endet, wenn der
Haken herausgenommen wird oder das Fenster zugeht. Spielt der Loop, bleibt
es stumm und setzt danach wieder ein (zuvor angekündigt: „es hört auf, wenn
der Loop zu spielen beginnt" — der Creator erfährt davon nichts, das
Anspielen wird in der Zeit nur nicht ausgeführt). Ohne Skizze gebaut, nach
Patriks Beschreibung; das Bild aus dem Test angesehen. Von Claude gesetzt:
die fünf Abstände in Schlägen statt Sekunden; die Auswahl wird nicht
gemerkt; die Farbe der hervorgehobenen Taste (die der Auswahl, heller).
Nicht geprüft: alles im Programm — auch, ob die Effekte am Clip (Echo, Hall)
beim Anspielen aus dem Creator überhaupt zu hören sind: der Creator spielt
ein Instrument an, kein Clip mit seinen Effekten.

**Stufen (Go für 11a, Patrik S115):** 11a Sample als Schicht — in drei
Schritten: der Kern ohne Fenster, der Creator nach der Skizze mit File...
und der Frage aus S2 a, Detect und Reference tone; 11b das Fenster Record
sample (Beleg-Test davor); 11c der Drum-Editor (nach dem Entscheid oben).

**Gebaut — 11a, Schritt 1 (S115), der Kern ohne Fenster:**
`loop/Sample` — der Ordner `samples` im Benutzerordner
(`ownSampleFolder`), `user:<name>` (`isOwnSample`,
`ownSampleFile`, `ownSamples`, `sampleFile`, `sampleTitle`), das
Dazukopieren für S2 a (`addToOwn`: Name aus dem Dateinamen, dieselbe
Datei wird wiedergenommen, bei anderem Inhalt eine Zahl dahinter),
`deleteOwnSample`; die dekodierten Daten einmal gemerkt, in 48000 Hz
Stereo (`sampleData`, `rememberSampleData`, `forgetSampleData`) — sie
gelten nicht mehr, sobald die Datei eine andere ist. `Oscillation::Sample`
und an der Schicht `sample`, `rootNote`, `fineCent`, `sampleStartMs`,
`schleife`, `loopFromMs`, `loopToMs`. `renderTone` spielt die
Aufnahme je Note schneller oder langsamer (Abstand zum Grundton, Fine tune
abgezogen, geradlinig zwischen den Abtastwerten gelesen); Sample start;
der Sustain loop wiederholt sein Stück, solange die Note dauert, und
blendet an der Naht bis 10 ms über, danach läuft die Aufnahme bis an ihr
Ende; Envelope, Filter und Drive gelten, Voices, Detune und Vibrato nicht;
Stereo bleibt Stereo. Ist nichts gemerkt, schweigt die Schicht.
`loadSounds` dekodiert die Aufnahmen der eingeschalteten Sample-Schichten
einmal über die Audio-Engine; fehlt eine, steht „Sample not loaded: …" im
Bericht. **`.lvinst` in Fassung 4** (`waveform: sample`, dazu `sample`,
`rootNote`, `fineTune`, `sampleStart`, `sustainLoop`, `loopFrom`,
`loopTo`, nur an einer Sample-Schicht geschrieben); Fassung 1 bis 3 lesen
weiter. Export und Import: neuer Bereich „Samples".
Von Claude gesetzt, nicht entschieden: eine hineinkopierte Datei behält
ihre Endung (S1 a nannte `<name>.wav` — das gilt für Aufnahmen), der Name
ohne Endung ist im Ordner eindeutig; als Sample gelten wav, flac, mp3, ogg,
aiff, aif; eine Datei an freiem Ort steht mit vollem Pfad in der `.lvinst`
(nicht relativ zu ihr); jedes Instrument wird als Fassung 4 geschrieben,
auch ohne Sample-Schicht — ein älteres LumiViz liest es dann nicht mehr;
die Überblendung an der Naht und ihre 10 ms; der Pegel einer Sample-Schicht
ist wie bei gerechneten halbiert (L6 a).
Nicht gebaut: alles im Creator (er bietet Sample noch nicht an), Detect,
Reference tone, die Frage aus S2 a, relative Pfade. Nicht geprüft: eine
echte Tondatei durch die BassEngine in eine Sample-Schicht (die Tests
nehmen einen gerechneten Sinus und die Engine aus Pappe). Im Programm ist
nichts zu sehen außer der Zeile „Samples" im Export-Dialog.

**Gebaut — 11a, Schritt 2 (S115), der Creator nach der Skizze:** in
**Waveform** steht **Sample**. Bei einer Sample-Schicht stehen darunter
**File** (Name, Länge, bei einem eigenen „· My samples"; „(none)" oder
„… (not found)") mit **File...**, **Root note** (C-1 bis G9), **Fine tune**
(−100 bis +100 ct), **Sample start** (ms), der Haken **Sustain loop**
(„repeat a part while the note is held") mit **Loop from** und **Loop to**
(Sekunden). Die drei Stellen reichen so weit wie die Aufnahme; Loop from
bleibt unter Loop to. Voices, Detune, Harmonics, Damping und Vibrato samt
seiner Überschrift fehlen. **File...** öffnet ein Menü mit den eigenen
Samples („My samples") und **From file...**; gibt es keine eigenen, gleich
den Dateidialog. Nach From file... fragt der Dialog aus S2 a („Where should
… be kept?" — **Copy the file to My samples (recommended)**, **Use it where
it is**, Cancel, Haken „Don't ask again"); liegt die Datei schon im Ordner
`samples`, fragt er nicht. Die gemerkte Wahl (`loop/sampleCopyChoice`) steht
unter Settings → Panels als **Chosen Sample Files** (Ask each time, Copy to
My samples, Use it where it is). Das obere Bild heißt bei einer
Sample-Schicht **The sample** und zeigt die Aufnahme als Fläche um die
Nulllinie, mit dem roten Griff für Sample start und dem blauen Bereich für
den Sustain loop; die Griffe tragen oben eine Fahne, der Zeiger wird in
ihrer Nähe zum Doppelpfeil, darunter steht „Red: sample start · blue:
sustain loop — drag them". Eine andere Aufnahme beginnt von vorn (Sample
start 0, Sustain loop aus, der Grundton bleibt). Beim ersten Einschalten
liegt der Sustain loop auf dem mittleren Teil (ein Viertel bis drei
Viertel). Die Daten für Bild und Länge verlangt der Creator über
`sampleRequested`; der Editor reicht es ans Panel, das mit der Audio-Engine
dekodiert und merkt. Lässt sich eine Aufnahme nicht laden, fragt er nicht
bei jedem Zug an einem Regler wieder.
Von Claude gesetzt, nicht entschieden: beim ersten Wechsel einer Schicht auf
Sample geht Sustain auf 100 %; das Menü hinter File... (die Skizze zeigte nur
den Knopf); die Wahl aus S2 a geht nicht mit „Settings" in einen Export; die
Überschrift Vibrato verschwindet auch bei Plucked string (sie stand dort
über nichts). Nicht gebaut: Detect, Reference tone (Schritt 3), Record...
(11b). Nicht geprüft: das Menü, der Dateidialog und die Frage im gezeigten
Fenster; eine echte Tondatei; der Zeigerwechsel.

**Gebaut — 11a, Schritt 3 (S115), Detect und Reference tone:** neu
`loop/Grundton` — `measureFundamental` misst die Periode einer Aufnahme an fünf
Stellen hinter dem Anschlag (die Abweichung von sich selbst je Verschiebung,
auf ihren laufenden Mittelwert bezogen, das Verfahren „YIN"; Bereich 40 bis
2000 Hz) und nimmt den mittleren Wert, wenn wenigstens die Hälfte der
Stellen auf einen halben Halbton übereinstimmt; sonst gibt es keinen klaren
Ton. Im Creator steht neben Root note **Detect**; darunter erscheint
„Detected: A3 +12 ct" mit **Apply** oder „No clear pitch found" ohne
Apply. Gemessen wird ab Sample start; erst Apply setzt Root note und Fine
tune (auf ganze Cent). Das Ergebnis gilt für die Schicht und die Aufnahme,
an der gemessen wurde, und verschwindet mit einer anderen. Unter der
Klaviatur steht bei einer Sample-Schicht der Haken **Reference tone**: die
Tasten spielen dann die gewählte Sample-Schicht allein und dazu einen Sinus
derselben Note (mit dem Transpose der Schicht, halb so laut).
**Damit ist 11a gebaut.**
Von Claude gesetzt, nicht entschieden: mit Reference tone spielt nur die
gewählte Schicht (wie „Selected layer only") — ein Instrument trägt
höchstens vier Schichten, der Sinus wäre sonst die fünfte; die Schwellen
der Messung (0,15 für eine Periode, ein halber Halbton für „einig"); Töne
unter 40 Hz und über 2000 Hz findet Detect nicht. Nicht geprüft: Detect an
einer echten Aufnahme (die Tests messen gerechnete Töne: Sinus, Töne mit
lauterem zweitem Teilton, die gezupfte Saite, einen Sägezahn, Rauschen);
ein Akkord. Die Messung des Grundtons ist dieselbe, die später das Autotune
(§3.2) braucht.

**Beleg vor 11b (S115) — BASS nimmt auf** (`test_LoopEvidenceRecording.cpp`,
gebaut ist nichts): an Patriks Rechner nennt BASS drei Eingänge — „Default",
„Microphone Array (Realtek(R) Audio)" und „Lautsprecher (Realtek(R) Audio)"
als **Mitschnitt der Ausgabe** (`BASS_DEVICE_LOOPBACK`). Neben der laufenden
`BassEngine` (sie hält ihr Ausgabegerät) öffnet `BASS_RecordInit(-1)` den
Standard-Eingang; `BASS_RecordStart` mit 48000 Hz, Stereo, float liefert
genau dieses Format, der Rückruf läuft in einem eigenen Thread, die Blöcke
sind 4800 Abtastwerte (100 ms), in einer Sekunde kamen 48000 Abtastwerte an
(zwei Läufe, größter Betrag 0,07 und 0,04 — der Eingang liefert Ton); nach
dem Stop kommt nichts mehr. Bis zum ersten Block vergehen rund 200 ms
(1204 und 1248 ms Wanduhr für 1000 ms Ton). Festgestellt dabei: der Stop
gibt einen Aufnahme-Kanal frei — nach `BASS_ChannelStop` gibt
`BASS_ChannelGetInfo` keine Auskunft mehr. **Folge für 11b:** die Aufnahme
geht über BASS, ohne weitere Bibliothek; der Pegel im Fenster kann höchstens
alle 100 ms neu kommen, wenn die Blockgröße bleibt (ein kürzerer Takt lässt
sich bei `BASS_RecordStart` verlangen — nicht erprobt); der Mitschnitt der
Ausgabe steht von selbst in der Liste der Eingänge. Der zweite Fall nimmt
auf und läuft deshalb nur mit `LUMIVIZ_RECORDING_EVIDENCE=1`. Nicht erprobt:
ein Rechner ohne Eingang, ein von Windows gesperrtes Mikrofon, das Aufnehmen
vom Mitschnitt, während das Programm selbst spielt.

**Gebaut — 11b, Schritt 1 (S115), der Kern ohne Fenster:**
`IAudioEngine` bekommt die Aufnahme — `getRecordDevices` (die Eingänge,
`isLoopback` = Mitschnitt der Ausgabe), `recordStart(deviceId, sampleRate,
maxSeconds)` (Stereo, float; endet von selbst, wenn die Menge voll ist),
`isRecording`, `recordedFrames`, `recordLevel` (der größte Betrag seit dem
letzten Aufruf, für die Pegelanzeige), `recordStop` (beendet, gibt den
Eingang frei und liefert das Aufgenommene). Vorgabe überall: die Engine
kann es nicht. Die `BassEngine` setzt es mit `BASS_RecordInit`,
`BASS_RecordStart` und einem Rückruf um, der unter einem Schloss sammelt;
die Blöcke kommen alle 20 ms (verlangt 25 ms, gemessen 960 Abtastwerte an
48000 Hz). Eine Aufnahme läuft neben der Ausgabe, mit oder ohne
`initialize`; `shutdown` gibt einen offenen Eingang frei.
Neu `loop/Aufnahme` — `withoutSilence` (der Ausschnitt ohne die Stille an den
Rändern: still ist, was unter 2 % der Spitze liegt; 5 ms davor und 30 ms
danach bleiben stehen), `peakIn`, `cutOut` (der Ausschnitt mit 2 ms
Blende an beiden Enden, auf Wunsch auf einen größten Betrag von 0,9
gehoben), `writeWav` (Stereo, 16 Bit), `suggestRecordingTitle`
(„Recording", „Recording 2", …), `saveRecording` (als `<name>.wav` zu
den eigenen Samples; ein vorhandenes Sample des Namens wird ersetzt, was
dazu gemerkt war, ist vergessen, Töne werden neu gerechnet).
Gemessen mit `LUMIVIZ_RECORDING_EVIDENCE=1`: eine halbe Sekunde verlangt, zu
Ende nach 504 ms mit genau 24000 Abtastwerten; nach 300 ms abgebrochen:
14400; eine geschriebene WAV liest die BassEngine auf 16 Bit genau wieder
(größte Abweichung 0,00003).
Von Claude gesetzt, nicht entschieden: die Aufnahme wird als 16-Bit-WAV
geschrieben (das liest jedes Programm; die Engine nimmt in float auf); die
Schwelle für Stille und die Luft davor und danach; die Blende von 2 ms;
Normalize hebt auf 0,9 wie die Klänge des Kits; ein vorhandenes Sample
desselben Namens wird ohne Frage ersetzt — die Rückfrage gehört ins Fenster
(Schritt 2). Nicht gebaut: das Fenster, Play und Repeat, Record... im
Creator. Im Programm ist nichts zu sehen.

**Gebaut — 11b, Schritt 2 (S115), das Fenster „Record sample":**
`loop/RecordingWindow` nach der gebilligten Skizze, als Werkzeugfenster.
Oben **Input** (die Eingänge der Engine; der Mitschnitt der Ausgabe heißt
„… — what the computer plays"; gewählt ist der Standard-Eingang, die Wahl
wird gemerkt, `loop/recordInput`) und **Level** (der größte Betrag seit dem
letzten Takt, −48 bis 0 dB auf die Breite gelegt). **● Record** und
**Stop**, daneben „Press Record — up to 30 s", „1.2 s recorded · up to
30 s", „2.0 s recorded". Lässt sich der Eingang nicht öffnen, steht dort
„Could not open this input. Is the microphone allowed for desktop apps in
the Windows privacy settings?", kommt nichts an, „Nothing arrived from this
input." — ohne eigenes Meldungsfenster. Nach 30 Sekunden endet die Aufnahme
von selbst. Das Bild zeigt die Aufnahme als Fläche (auf ihre Spitze
bezogen, auch eine leise ist zu sehen) mit zwei roten Griffen; was
außerhalb liegt, ist grau überdeckt; eine blaue Linie zeigt, wo gespielt
wird. Darunter „Drag the two handles to trim · grey parts are cut off on
save · blue: play position". **▶ Play** (wird zu „■ Stop playing") spielt
den Ausschnitt über einen eigenen Mixer, mit **Repeat** in Dauerschleife;
ein gezogener Griff gilt ab dem nächsten Block, zu hören ist, was
gespeichert würde (Blende an den Enden, Normalize). Daneben „Trimmed:
1.00 s to 1.50 s · 0.50 s"; ein Ausschnitt wird nicht kürzer als 10 ms.
**Trim silence at both ends** (anfangs an: nach jeder Aufnahme stehen die
Griffe an den Rändern des Tons; aus: die ganze Aufnahme) und **Normalize
level**. **Name** mit dem Vorschlag „Recording", darunter „File: My files ·
samples · <name>.wav", bei einem vergebenen Namen „— replaces the one
there". **Save and use** fragt bei einem vergebenen Namen nach, schreibt
den Ausschnitt, meldet `saved(user:<name>)` und schließt; **Cancel**
und das Schließen fragen, wenn eine Aufnahme ungespeichert ist.
`CurveImage` kann dafür den Bereich als Zuschnitt zeichnen (`setOutsideGray`)
und eine Linie ohne Griff (`setPositionCursor`). Neu `ExcerptSource`: die Quelle
im Mixer, die den Ausschnitt spielt.
Von Claude gesetzt, nicht entschieden: während der Aufnahme zeigt das Bild
noch nichts (nur Pegel und Dauer); der Player und der Loop werden beim
Aufnehmen und Anhören nicht angehalten — spielt gerade Musik, nimmt ein
Mikrofon sie mit auf; die Skala des Pegels; die 10 ms. Nicht gebaut: der Weg
ins Fenster — **niemand öffnet es noch** (Schritt 3: Record... im Creator).
Nicht geprüft: das Fenster mit der echten Engine (die Tests nehmen eine
Engine aus Pappe), der Zeitgeber, die Rückfragen, der Pegel an einem echten
Eingang, das Anhören über die Lautsprecher.

**Gebaut — 11b, Schritt 3 (S115), Record... im Creator:** bei einer
Sample-Schicht steht unter der Zeile File neben **File...** der Knopf
**Record...** (`creatorSampleRecord`). Er öffnet das Fenster „Record sample"
von vorn (keine Aufnahme, der nächste freie Name); es ist ein Fenster je
Creator und wird wiederverwendet. **Save and use** dort setzt die Aufnahme
in die gewählte Sample-Schicht (`user:<name>`); wie bei jeder anderen
Aufnahme beginnt sie von vorn (Sample start 0, Sustain loop aus). Wird
unter einem vorhandenen Namen neu aufgenommen, nennt die Schicht dasselbe,
und Bild, Länge und Töne folgen der neuen Aufnahme; ein Ergebnis von Detect
gilt nicht weiter. Die Audio-Engine bekommt das Fenster beim Öffnen: das
Panel nennt sie dem Editor (`setEngineProvider`), der dem Creator.
**Damit ist 11b gebaut und im Programm erreichbar:** Loop-Panel → Clip
eines Instrument-Musters → Edit instrument... → eine Schicht mit Waveform
Sample → Record....
Von Claude gesetzt: File... und Record... stehen in einer eigenen Zeile
unter dem Dateinamen (die Skizze zeigte den Namen und File... in einer
Zeile — zwei Knöpfe hatten daneben keinen Platz). Nicht geprüft: alles im
Programm — aufgenommen, angehört und gespeichert ist bisher nur gegen die
Engine aus Pappe und, im Kern, über die BassEngine ohne Fenster.

### Die Palette der Instrumente (Stufe 14, P1 a)

Im Instrument-Editor steht neben dem Namen des Instruments **Browse...** und
öffnet das Fenster „Instruments" — gebaut nach dem Vorbild des
Palettenfensters der Effektkette (`UI/panels/EffectPaletteWindow.hpp`, S79).
Es bleibt offen und zeigt die Instrumente als Baum nach Art (vorgeschlagen:
Keys, Bass, Lead, Pads and strings, Plucked, Wind, Percussion, Unusual, My
files), mit Suchfeld, Favorites, Recently used und einem Satz Beschreibung.
Ein Klick spielt das Instrument an, Doppelklick oder **Use** setzt es in das
Muster des offenen Instrument-Editors. **Dazu Patrik:** Sortieren oder
Filtern nach **Genre**.

**Die Skizze (gebilligt, Patrik S114; nicht gebaut):**

- **Im Instrument-Editor** fällt die Dropdown-Liste weg. In der Zeile steht
  der Name des Instruments als Text, daneben **Browse...**, dann wie bisher
  **Edit instrument...**, **Load instrument...**, Volume, Pan, M.
- **Das Fenster „Instruments"** ist nicht modal und bleibt offen. Oben
  **Search** und rechts **Genre** (Auswahlfeld, „All" und die Genres).
  Darunter die Zeile „For pattern: <Name des Musters>". Dann der Baum:
  **★ Favorites**, **Recently used**, die Arten mit Zahl (Keys, Bass, Lead,
  Pads and strings, Plucked, Wind, Percussion, Unusual) und **My files**.
  Unten der Detailbereich: Titel, Art und Genres in einer Zeile, ein Satz
  Beschreibung, dann **Preview note** (Auswahl der Tonhöhe), **Play**,
  **★** (Favorit; bis S115 „Favorite") und rechts **Use**; darunter der Hinweis „Click plays the
  instrument · double-click uses it in the pattern".
- **Klick** spielt einen Ton, einen Schlag lang; **Play** noch einmal.
  **Preview note** stellt sich je Art vor (Bass tief, sonst C4).
  **Doppelklick**, Enter oder **Use** setzt das Instrument ins Muster (ein
  Schritt für Undo) und rückt es in „Recently used". **Search** sucht in
  Titel, Art, Genre und Beschreibung; **Genre** filtert, Arten ohne Treffer
  verschwinden. Ohne offenen Instrument-Editor ist **Use** grau und statt
  „For pattern" steht „Open an instrument pattern to use an instrument".
- **Die 49 Instrumente nach Art** (von Claude nach dem Titel zugeordnet,
  nicht nach Klang): Keys 7 (Piano, House Piano, Tine Piano, Organ, House
  Organ, Clavinet, Chord Stab) · Bass 10 (Bass, Acid, Sub, Growl, Rolling,
  Slap, 808, Reese, Round, Upright) · Lead 4 (Lead, Trance Lead, Super Saw,
  Hoover) · Pads and strings 4 (Strings, Violin, Warm Pad, Fifth Pad) ·
  Plucked 7 (Guitar, Clean, Muted, Nylon, Overdrive Guitar, Pluck, Trance
  Pluck) · Wind 3 (Brass, Flute, Sax) · Percussion 8 (Bell, Kalimba,
  Marimba, Steel Drum, Vibraphone, Clave, Conga, Cowbell) · Unusual 6 (Alien
  Choir, Cascade, Siren, Broken Radio, Ghost, Reverse Swell).
- **Von Claude gesetzt, nicht entschieden:** Genre ist ein Filter, der Baum
  bleibt nach Art; ein Instrument trägt mehrere Genres, die erste Zuordnung
  aus den Loops unter `asset/loop/genres` abgelesen (ausgezählt in S114:
  Slap Bass etwa nur in Funk), die Loops direkt unter `asset/loop` noch
  nicht; die Dropdown-Liste fällt ganz weg. Nicht in der Skizze: ein
  Instrument auf einen Clip im Panel Loop ziehen.

**Entscheid F3 b (Patrik S114):** die `.lvinst` bekommt drei Felder, die
fehlen dürfen — `category` (eine der acht Arten), `genres` (Liste),
`description` (ein Satz) — und geht auf **Fassung 3**; Fassung 1 und 2
werden weiter gelesen, ein älteres LumiViz lehnt eine neu gespeicherte Datei
ab. Ohne `category` steht ein Instrument unter „Unusual", ohne `genres` nur
bei „All". Der Creator bekommt **Type**, **Genres**, **Description**; die 49
Dateien werden von `make_examples.py` und `make_genres.py` neu geschrieben.
Verworfen a (dieselben Felder, Fassung bleibt 2), c (eine Katalogdatei
daneben).

**„My files" und die Reihenfolge (Entscheid D1 b, Patrik S114):** woher
eigene Instrumente kommen, wurde mit der Datenablage als Ganzes geklärt und
gebaut, bevor Stufe 14 begann —
[Datenablage_Konzept.md](../core-services/Datenablage_Konzept.md).

**Entscheid P2 a (Patrik S114) — eigene Namen sind ein eigener Raum:** ein
eigenes Instrument liegt als `<name>.lvinst` im Benutzerordner unter
`instruments`, und ein Muster nennt es als **`user:<name>`** (Vorbild `kit:`).
Ein mitgeliefertes heißt weiter `piano`; ein eigenes `piano` verdrängt es
**nicht** — ein Loop klingt, wie er gespeichert wurde. Im Fenster steht das
eigene unter „My files". **Save** im Creator schreibt unter einem Namen in
den Benutzerordner (bei einem mitgelieferten als eigene Kopie), **Save as...**
mit Dateidialog bleibt, eine Datei an freiem Ort steht wie bisher beim Pfad
im Muster. Verworfen b (wie bei den Presets: das eigene verdrängt — ein
Instrument wird bei jedem Abspielen nachgeschlagen, ein eigenes `piano`
färbte jeden Loop um, auch nach einem Import auf einem anderen Rechner).
**Vorgemerkt (Patrik: „oder optional Schalter für c"):** im Creator bei
einem mitgelieferten **Replace the built-in one for all loops** — nur dann
verdrängt dieses eine; nicht gebaut.

**GEÄNDERT — Entscheide E1 a und E1b c (Patrik S117):** Anlass: drei
Instrumente lagen nach **Save as...** lose in der Wurzel des Benutzerordners,
der Dateidialog hatte dort begonnen, und „My files" zeigte sie nicht.
**E1 a:** Save as... fragt nur noch nach dem Namen — derselbe Dialog „Save
instrument" wie Save bei einem mitgelieferten — und schreibt immer eine Kopie
nach `instruments` (der Ordner wird angelegt); das Muster nennt danach
`user:<name>`. Einen Dateidialog zum Speichern gibt es im Creator nicht mehr;
der Satz „Save as... mit Dateidialog bleibt" oben gilt nicht mehr. Lesen
bleibt: Load instrument... und From file... nehmen eine Datei von jedem Ort,
und **Save** schreibt eine so geladene an ihren Ort. **E1b c:** ein
mitgeliefertes Instrument wird nie überschrieben und nicht verdrängt — der
Dialog sagt es nur („… is an original LumiViz instrument. Originals are not
overwritten …"), die Kopie kommt zu My files, der vorgeschlagene Name lässt
sich behalten oder ändern. Verworfen bei E1b: a (ersetzen über eine Fassung
unter `instruments\replaced` mit Restore original — Patrik: „wollen wir, dass
das Original überschrieben wird? eigentlich nicht") und b (die Datei neben
der Exe schreiben — jeder Bau stellte sie wieder her). Der vorgemerkte
Schalter **Replace the built-in one for all loops** ist damit **nicht** mehr
vorgemerkt. Gebaut S117: `InstrumentCreator::copySentence` (drei Sätze: neu,
mitgeliefert, schon eine eigene Datei), `askForFilePath` entfällt,
`saveAs` bleibt für die geladene Datei. Von Claude gesetzt: der
Wortlaut der Sätze und des Tooltips („Save a copy to My files under a new
name"). Im Programm nicht gesehen.

**Entscheid E2 a (Patrik S117):** die drei losen Dateien liegen jetzt unter
`instruments` (von Hand verschoben, kein Code). **Entscheid E3 a (Patrik
S117) — Load instrument... holt die Datei zu den eigenen:** der Dateidialog
bleibt (eine fremde Datei liegt irgendwo; beim ersten Mal beginnt er in den
Dokumenten), danach die Frage „Where should <datei> be kept?" mit **Copy
the file to My files (recommended)** (vorbelegt), **Use it where it is**,
**Cancel** — dieselbe wie bei Sample file... (S2 a). Kopieren:
`addToOwnInstruments` legt die Datei Byte für Byte unter `instruments`
ab, sie heißt nach ihrer Datei, bei vergebenem Namen mit `_2`, `_3` …; liegt
dieselbe Datei schon da, entsteht keine zweite; das Muster nennt
`user:<name>`. Am Ort lassen: wie bisher der Pfad im Muster. Liegt die
gewählte Datei schon im Ordner der eigenen, wird nicht gefragt.
`InstrumentEditor::takeInstrumentFile`. Verworfen: b (nur der Startordner
`instruments` — den zeigt Browse... schon, und der Pfad im Muster bliebe),
c (nichts). Von Claude gesetzt, nicht entschieden: kein „Don't ask again"
wie bei den Samples; der Wortlaut; From file... im Creator bleibt ohne
Frage (es liest nur eine Schicht heraus); was kein Instrument ist, wird
nicht kopiert. Nicht geprüft: die Frage im gezeigten Fenster. Im Programm
nicht gesehen.

**Gebaut — 14a (S114), das Modell:** `Instrument` trägt `art`, `genres`,
`description_text`; `kInstrumentFormatVersion` 3 (1 und 2 werden gelesen, die Felder
dürfen fehlen; eine unbekannte Art gilt als `unusual`, bleibt in der Datei
aber stehen). `instrumentKinds`, `validKind`, `kindTitle`. Eigene:
`kOwnPrefix`, `ownInstrumentFolder`, `ownName` (aus dem Titel:
klein, `a`–`z`, Ziffern, `_`), `isOwnName`, `ownFile`,
`ownInstruments` (jedes Mal neu gelesen), `saveOwn`,
`deleteOwn`; `holeInstrument` kennt `user:<name>` und sucht nur Namen,
die `ownName` bildet — ein Muster kann so nichts außerhalb des Ordners
nennen. Fehlt ein eigenes, meldet es der Bericht des Kits wie ein fehlendes
mitgeliefertes („Instrument not found"). **Die 49 Dateien** stehen in
Fassung 3: `asset/loop/instrument_catalog.py` trägt Art und Beschreibung in
einer Tabelle und zählt die Genres aus den mitgelieferten Loops (24 Genres;
Guitar und Violin stehen in keinem Loop und tragen keins). Die vierzehn
Dateien aus S110 waren noch Fassung 1 (flach) und sind dabei zu einer
Schicht geworden — gegen den Stand im Repo geprüft: Titel, Lautstärke und
jeder Wert jeder Schicht gleich. Im Programm ist davon nichts zu sehen.

**Gebaut — 14b (S114), der Creator; Skizze gebilligt, Patrik S114:** unter
der Kopfzeile eine zweite: **Type** (Auswahl der acht Arten), **Genres**
(Textfeld, mit Kommas getrennt; es schlägt beim Tippen die vorhandenen
Genres für das Stück hinter dem letzten Komma vor), **Description** (ein
Satz, höchstens 200 Zeichen). Eine Änderung dort zählt wie jede andere
(Stern, Reset). **Save** ist wählbar, sobald etwas geändert ist: bei einem
eigenen Instrument schreibt es an seinen Ort (im Benutzerordner bleibt es
`user:<name>`); bei einem mitgelieferten oder neuen öffnet es den Dialog
„Save instrument" — ein Satz, dass die Kopie zu „My files" kommt und das
mitgelieferte bleibt; das Feld **Name** mit dem Vorschlag; darunter „File:
<name>.lvinst", mit „— replaces the one in My files", wenn es den Namen
schon gibt; **Cancel**, **Save**; danach bei vergebenem Namen die Rückfrage
„Replace it?". **Save as...** bleibt der Weg an einen freien Ort (seit S117
nicht mehr: derselbe Dialog, siehe E1 a oben). In der
ersten Zeile steht nach dem Speichern „My files: <datei>". Der Creator
meldet `saved(soundRef)` — `user:<name>` oder den Pfad —, der Editor
setzt sie ins Muster. **GEÄNDERT gegenüber S110:** Save war bei einem
mitgelieferten Instrument grau. Von Claude gesetzt: der Vorschlag ist der
Titel mit der ersten freien Zahl, solange er der der Vorlage ist; ein
umbenannter, freier Titel gilt, wie er ist; beim Schließen mit
Ungespeichertem führt **Save** bei einem mitgelieferten jetzt in denselben
Dialog (vorher der Dateidialog). Nicht geprüft: der Dialog selbst und die
Vorschläge im gezeigten Fenster.

**Gebaut — 14c (S114), das Fenster und Browse...:** `loop/InstrumentPalette`
nach der Skizze oben. Im Instrument-Editor steht der Name des Instruments
fett als Text — bei einem eigenen „Titel (My files)", bei einer Datei
„Titel (datei.lvinst)", sonst „name (not found)" —, daneben **Browse...**;
die Dropdown-Liste ist weg. Das Fenster gehört dem Editor, folgt der Basis,
die er zeigt, und wählt beim Öffnen ihr Instrument, ohne es anzuspielen.
Der Baum: **Favorites** und **Recently used** (nur wenn sie etwas tragen,
höchstens acht zuletzt benutzte), die acht Arten mit der Zahl dahinter
(„Bass  (10)"), **My files**; ohne eigenes Instrument steht dort „Save an
instrument in the creator to see it here". Ein Kopf ohne Treffer
verschwindet. Unten „**Slap Bass** · Bass · Funk", bei einem eigenen dazu
„My files (name.lvinst)", darunter der Satz und die Zahl der Schichten.
**Preview note** bietet C1 bis C6 und stellt sich bei jeder Wahl auf die
Art (Bass C2, sonst C4). Ein Rechtsklick auf ein Instrument: Use, Play, Add
to / Remove from Favorites; bei einem eigenen dazu **Show in folder** und
**Delete** (mit Rückfrage; es verschwindet auch aus Favorites und Recently
used). Aus der Suche führt Pfeil hinunter in den Baum, Enter verwendet.
Speichert der Creator, liest das Fenster neu und wählt das Gespeicherte.
Favoriten und zuletzt benutzte merkt die App als Namen, wie ein Muster sie
nennt (`instrumentPalette/favorites`, `/recent`); sie gehen mit „Settings"
in einen Export. Das Anspielen läuft über `instrumentToneRequested`, denselben
Weg wie im Creator. **GEÄNDERT gegenüber S110:** keine Dropdown-Liste mehr.
Von Claude gesetzt: ein eigenes Instrument steht nur unter „My files",
nicht zusätzlich unter seiner Art; die Suche nimmt mehrere Worte, alle
müssen vorkommen; ein gewähltes, das der Filter verbirgt, ist nicht mehr
gewählt. Nicht gebaut: der Schalter aus P2 c. Nicht geprüft: das Menü, die
Tasten und das Fenster neben dem Editor im Programm. **Stufe 14 ist damit
gebaut.**

**Befund und Entscheid Z1 a (Patrik, S115) — Ctrl+Z im Fenster:** im
Programm nahm Ctrl+Z nach **Use** nichts zurück, erst nach einem Klick ins
Panel Loop. Ursache: Ctrl+Z ist das Kürzel von Edit → Undo im Hauptfenster
und gilt nur, solange dieses aktiv ist; das Fenster Instruments ist ein
eigenes Fenster (`Qt::Window`) und nach Use das aktive. Gebaut: das Fenster
trägt selbst zwei Kürzel (Undo: Ctrl+Z; Redo: Ctrl+Y, Ctrl+Shift+Z) und
bittet über `undoRequested` den Editor, der das Panel, das Panel
ruft Undo bzw. Redo des Programms (`ICommandBus`) — denselben Schritt wie
Edit → Undo, also den letzten des ganzen Programms, nicht nur den am Loop.
In der Suche gehören die Tasten dem Eingabefeld. Verworfen: b (das Fenster
als Werkzeugfenster am Hauptfenster — reicht alle Kürzel durch, ändert aber
das Verhalten des Fensters), c (nur beschreiben). Die Wahl im Fenster folgt
einem Undo nicht: markiert bleibt, was zuletzt angeklickt war. Nicht
geprüft: die Taste im gezeigten Fenster (der Test löst das Kürzel aus, er
drückt es nicht); ob Ctrl+Z im Instrument-Creator ankommt, der genauso am
Editor hängt.

### Mehrfachauswahl in den Editoren (Stufe 13, Wunsch Patrik S113)

Die Skizze ist gebilligt und steht in §4i.

---

## 4i. Mehrfachauswahl in den Editoren (Stufe 13 — Skizze gebilligt, Patrik S113; nicht gebaut)

Wunsch Patrik S113: im Drum-Editor und im Instrument-Editor mehrere Schritte
oder Noten zugleich markieren, kopieren, das Teilmuster an anderer Stelle
einfügen, oder mehrere zusammen verschieben. Bisher stand beides in §4d und
§4f unter „Nicht drin".

**Das Markieren.** Im Loop-Panel zieht man den Rahmen auf freier Fläche; in
den Editoren setzt ein Klick dort schon einen Schritt oder eine Note, und
Ziehen malt Schritte oder verlängert die neue Note. Deshalb:

| Geste | Drum-Editor | Instrument-Editor |
|---|---|---|
| **Shift+Ziehen** | ein Rahmen über Schritte, auch über mehrere Spuren; markiert ist der ganze Bereich, auch seine leeren Schritte | ein Rahmen über Noten; markiert sind die Noten, die er berührt |
| **Ctrl+Klick** | nimmt einen Schritt dazu oder heraus | nimmt eine Note dazu oder heraus |
| **Ctrl+A** | alle Schritte des Musters | alle Noten |
| **Esc**, Klick ins Leere | hebt die Marken auf | hebt die Marken auf |

Markierte Schritte und Noten tragen den Rand in der Markierfarbe. Unter dem
Raster steht eine Zeile: ohne Auswahl, wie man markiert („Shift+drag
selects"); mit Auswahl, wie viel markiert ist und was die Tasten tun — im
Drum-Editor etwa „16 steps in 2 tracks selected · Ctrl+C copy · Ctrl+V paste
at the marker · arrow keys move", im Instrument-Editor „3 notes selected ·
drag moves them together · Ctrl+C copy · Ctrl+V paste at the marker · Ctrl+D
duplicate".

**Was mit dem Markierten geht:**

- **Ctrl+C**, **Ctrl+X**, **Ctrl+V** — kopieren, ausschneiden, einfügen; dazu
  Einträge im Menü des Rechtsklicks.
- **Die Einfügemarke:** ein Klick in die Kopfzeile mit den Taktnummern setzt
  eine gestrichelte Marke (in der Skizze mit „paste" beschriftet). Ctrl+V
  fügt dort ein; die Marke rückt danach um die eingefügte Länge weiter —
  mehrmaliges Ctrl+V füllt so mehrere Takte. Im Menü des Rechtsklicks
  außerdem **Paste here** für die Stelle unter der Maus.
- **Ctrl+D** — die Auswahl direkt hinter sich selbst noch einmal einfügen.
- **Verschieben:** im Instrument-Editor eine der markierten Noten ziehen —
  alle gehen in Zeit und Tonhöhe mit. In beiden Editoren die Pfeiltasten:
  links und rechts um einen Schritt, hinauf und hinunter um eine Spur oder
  einen Halbton, mit Shift um eine Oktave.
- **Entf** — löscht die markierten Noten oder leert die markierten Schritte.
- **Zwischen Mustern:** das Kopierte bleibt gemerkt, wenn der Editor eine
  andere Basis zeigt — so kommt ein Teilmuster von einer Basis in eine andere.
- Die **Lautstärken** je Schritt und je Note gehen mit.
- Jede dieser Aktionen ist **ein Schritt für Undo**.

**Einfügen im Drum-Editor — Entscheid V1 a (§3):** Ctrl+V **ersetzt** am Ziel
genau den kopierten Bereich: wo die Kopie einen Schritt hat, steht danach
einer; wo sie leer ist, ist es danach leer. Im Menü des Rechtsklicks
zusätzlich **Paste and keep existing steps**, das nur dazulegt. Im
Instrument-Editor kommen Noten dazu; nur eine Note auf demselben Schritt und
derselben Tonhöhe wird ersetzt.

**Mit der Skizze gebilligt (von mir vorgeschlagen):**

- Im Drum-Editor wird nach **Spurplatz** eingefügt: die erste kopierte Spur
  landet in der Spur, in der die Auswahl begann. Hat das Zielmuster weniger
  Spuren, fallen die überzähligen weg.
- Im Instrument-Editor behalten eingefügte Noten ihre **Tonhöhe**; sie sind
  danach markiert und lassen sich als Gruppe ziehen.
- Was über das Ende des Musters hinausreicht, wird abgeschnitten — der
  Editor **sagt dann, wie viel nicht gepasst hat**, statt es still
  wegzulassen.
- Die Einfügemarke ist nur eine Stelle im Fenster; sie steht nicht in der
  Datei.

**Nicht drin:** Kopieren in die Ablage des Systems (also nicht zwischen zwei
LumiViz-Fenstern); einen Bereich von Schritten im Drum-Editor mit der Maus
verschieben (dort nur Pfeiltasten — Ziehen malt); die Lautstärke aller
markierten Noten auf einmal stellen.

**Dazugekommen beim Bau (Wunsch Patrik S113, „mit Tastenkombination c
möglich?"):** **Alt+Pfeil links / rechts** dreht die Auswahl in der Zeit **im
Kreis** — was hinten über das Ende des Musters geht, kommt vorn wieder
herein. Die Pfeiltasten ohne Alt bleiben beim Verschieben mit Anhalten am
Rand (V3 a). Eine Note, die nach dem Drehen über das Ende reichte, wird dort
gekürzt (eine Note endet mit ihrem Muster). Die Tasten Alt+Pfeil sind von mir
gesetzt.

### Die Regeln (gebaut, 13a)

`loop/Selection.hpp`, reine Funktionen auf dem Modell — die Editoren rufen sie
noch nicht, **im Programm ist nichts davon zu sehen**:

- **Schritte** (`StepPlace`: Spur und Schritt): `copySteps` (jeder
  Teil mit seiner Lage zur oberen linken Ecke der Auswahl und seiner
  Lautstärke; leere Schritte zählen mit), `insertSteps` (ersetzen nach
  V1 a oder dazulegen; gibt zurück, wie viele gesetzte Schritte keinen Platz
  hatten), `clearSteps`, `shiftSteps` (V3 a), `rotateSteps`.
- **Noten** (`NotePlace`: Schritt und Tonhöhe): `copyNotes`,
  `insertNotes` (gibt zurück, wie viele Noten hinter dem Ende begonnen
  hätten und wie viele gekürzt wurden), `deleteNotes`, `shiftNotes`
  (V3 a), `rotateNotes`.

**Von mir gesetzt, nicht entschieden:** beim Einfügen zählen als „hat nicht
gepasst" nur **gesetzte** Schritte — ein leerer Schritt der Kopie, der über
das Ende fällt, wird nicht gemeldet. Beim Versetzen und Drehen ersetzt ein
markierter Schritt, was an seinem Ziel stand; eine markierte Note ersetzt
eine nicht markierte auf demselben Schritt und derselben Tonhöhe.

Geprüft in `test_LoopSelection.cpp`, fünf Fälle ohne Fenster.

### Im Drum-Editor (gebaut, 13b)

`StepGrid` in `loop/DrumEditor.hpp` trägt die Marken, die Einfügemarke
und das Gemerkte; der Editor zeigt darunter die Hinweiszeile
(`drumSelection`). Gebaut wie die Skizze. **Dazu von mir gesetzt, nicht
entschieden:**

- **Die Einfügemarke gibt es immer** (am Anfang auf Takt 1): eine
  gestrichelte Linie mit einem kleinen Dreieck im Kopf. Ein Klick in die
  Zeile der Takte setzt sie auf den Schritt unter der Maus, hinter dem
  letzten Schritt auf das Ende.
- **Eingefügt wird in der Spur, in der die kopierte Auswahl begann** — auch
  nach dem Wechsel in eine andere Basis. **Paste here** nimmt die Spur und
  den Schritt unter der Maus.
- **Ein Klick ohne Taste setzt weiter einen Schritt; die Marken bleiben
  dabei stehen.** Aufgehoben werden sie mit Esc oder einem Klick unter die
  Spuren.
- **Ctrl+Shift+V** legt dazu, wie **Paste and keep existing steps** im Menü.
- **Mehrere Pfeiltasten hintereinander** rechnen von der Stelle, an der die
  Auswahl beim ersten Druck stand: ein Schritt, den sie unterwegs überfährt,
  ist danach wieder da. Nur wo sie am Ende liegt, ersetzt sie. Jeder
  Tastendruck ist ein Schritt für Undo.
- Die Meldung „n step(s) did not fit into the pattern" steht vorn in der
  Hinweiszeile, bis die nächste Aktion sie ablöst.
- Mit Shift gezogen kommt bei gehaltener Ctrl-Taste der Rahmen zu den Marken
  dazu.
- Ändert sich das Muster von außen (Bars, Raster, Undo), bleiben die Marken,
  wo es ihre Schritte noch gibt — sie wandern nicht mit dem Inhalt.

**Nicht drin:** Shift+Ziehen in der Zeile Step volume; die Marken nach Undo
dorthin zurücksetzen, wo sie vorher standen.

Geprüft in `test_LoopDrumEditor.cpp` (ein Fall mit sieben Teilen, über Maus
und Tasten am Raster); `LUMIVIZ_DRUM_MARKS_IMAGE=<datei.png>` legt ein Bild
des Editors mit markiertem Bereich und Einfügemarke ab — angesehen. **Nicht
geprüft:** das Menü des Rechtsklicks; ob die Tasten im gezeigten Fenster beim
Raster ankommen (es bekommt den Fokus mit dem Klick). **Im Programm nicht
gesehen.**

### Im Instrument-Editor (gebaut, 13c)

`NoteGrid` in `loop/InstrumentEditor.hpp` trägt die Marken, die
Einfügemarke und das Gemerkte; der Editor zeigt darunter die Hinweiszeile
(`instrumentSelection`). Gebaut wie die Skizze: Shift+Ziehen zieht einen
Rahmen, Ctrl+Klick nimmt eine Note dazu oder heraus, Ctrl+A, Esc; Ctrl+C,
Ctrl+X, Ctrl+V an der Einfügemarke, Ctrl+D, Entf; eine von mehreren
markierten ziehen bewegt alle in Zeit und Tonhöhe; Pfeiltasten (hinauf und
hinunter ein Halbton, mit Shift eine Oktave), Alt+Pfeil dreht im Kreis.
**Dazu von mir gesetzt, nicht entschieden:**

- **Der Rechtsklick auf eine Note** löschte sie in 13c weiter wie seit S110,
  das Menü (Copy, Cut, Paste here, Duplicate, Delete, Select all) öffnete
  sich nur auf einer freien Stelle oder einer von mehreren markierten Noten.
  **Mit 13d abgelöst** durch den Haken „Right-click deletes", siehe unten.
- **Ein Klick auf eine Note markiert nur sie**; ein Klick auf eine freie
  Stelle setzt weiter eine neue Note, die danach markiert ist.
- **Ein Klick ohne Zug** auf eine von mehreren markierten lässt beim
  Loslassen nur sie markiert; die Kante einer Note gehört immer ihr allein.
- **Gruppe ziehen:** ist für eine der Noten kein Platz mehr (ein Rand),
  bleibt die Gruppe an der letzten Stelle, an der Platz war. Eine nicht
  markierte Note auf demselben Schritt und derselben Tonhöhe wird ersetzt.
- **Mehrere Pfeiltasten hintereinander** rechnen vom Stand beim ersten Druck:
  eine Note, die die Auswahl unterwegs überdeckt, ist danach wieder da.
- **Paste here** fügt ab dem Schritt unter der Maus ein, in den Tonhöhen der
  Kopie.
- Die Meldung nennt beides getrennt: „n note(s) did not fit into the
  pattern" und „n note(s) shortened at the end of the pattern" — auch nach
  dem Drehen, wenn eine Note am Ende gekürzt wurde. Zurückgedreht bekommt sie
  ihre Länge wieder, solange dieselbe Auswahl gedreht wird.
- Bei einer einzelnen markierten Note nennt die Hinweiszeile auch
  „Shift+drag selects several".

**Nicht drin:** die Lautstärke aller markierten Noten auf einmal (die Zeile
Note vol. gilt weiter der gewählten Note oder allen an einem Schritt); der
Rahmen rollt den Ausschnitt nicht mit.

Geprüft in `test_LoopInstrumentEditor.cpp` (ein Fall mit sechs Teilen, über
Maus und Tasten am Raster); `LUMIVIZ_INSTRUMENT_MARKS_IMAGE=<datei.png>` legt
ein Bild des Rasters mit drei markierten Noten und der Einfügemarke ab —
angesehen. **Nicht geprüft:** das Menü selbst; die Tasten im gezeigten
Fenster. **Im Programm nicht gesehen.**

### Der Haken „Right-click deletes" (gebaut, 13d — Wunsch Patrik S113)

Beim Bau von 13c stieß die Skizze (Einträge im Menü des Rechtsklicks) auf das
Verhalten seit S110 (der Rechtsklick auf eine Note löscht sie). Patrik: ein
Haken im Editor schaltet das Löschen mit Rechtsklick ein; sonst steht im Menü
ein Eintrag dafür — in beiden Editoren.

- **Haken aus (Vorgabe):** der Rechtsklick öffnet immer das Menü. Im
  Instrument-Editor markiert er dabei die Note unter der Maus, das Menü hat
  **Delete**. Im Drum-Editor hat es **Clear steps** für die markierten — und
  ohne Marken **Clear this step** für den Schritt unter der Maus.
- **Haken an:** der Rechtsklick löscht die Note oder leert den gesetzten
  Schritt unter der Maus sofort, ohne Menü. Auf einer von mehreren markierten
  und auf einer freien Stelle öffnet sich weiter das Menü.
- Der Haken steht rechts neben der Hinweiszeile unter dem Raster
  (`drumRightClickDeletes`, `instrumentRightClickDeletes`).

**Von mir gesetzt, nicht entschieden:** anfangs aus — damit löscht der
Rechtsklick im Instrument-Editor **nicht mehr von selbst**, anders als seit
S110; die App merkt die Stellung **je Editor** (`loop/drumRightClickDeletes`,
`loop/notesRightClickDeletes`), nicht für beide gemeinsam.

Geprüft: der Haken, seine Wirkung und das Merken in `test_LoopDrumEditor.cpp`
(ein Teil mehr im Fall zu den Marken); im Instrument-Editor die Wirkung am
Raster in zwei Fällen von `test_LoopInstrumentEditor.cpp` — der Haken selbst
dort nur auf sein Dasein (der Fall hat keine eigenen Einstellungen und soll
die des Rechners nicht verstellen).

**Vor dem Bau geklärt** (Patrik S113):

- **V2 a — verstreute Schritte:** kopiert werden genau die markierten
  Schritte mit ihrer Lage zueinander. Einfügen ersetzt am Ziel nur diese
  Stellen; was dazwischen liegt, bleibt. Ein Rahmen ist nur der Fall, in dem
  alle Schritte eines Rechtecks markiert sind. Verworfen: b — das
  umschließende Rechteck zählt (ein Ctrl+Klick auf zwei entfernte Schritte
  leerte beim Einfügen alles dazwischen, ohne dass es markiert war).
- **V3 a — Pfeiltasten am Rand:** stößt eines der markierten Teile an einen
  Rand (Anfang oder Ende des Musters, oberste oder unterste Spur, C1 oder
  C7), bewegt sich die ganze Auswahl in diese Richtung nicht weiter; nichts
  geht verloren. Verworfen: b — abschneiden (bei gehaltener Taste ein
  schleichender Verlust); c — in der Zeit im Kreis laufen (ein nützlicher
  Handgriff, aber ein anderer als Verschieben; später als eigener Befehl
  denkbar).

---

## 4j. Signal path: Filter und Effekte als Kette (Stufe 16 — Skizzen gezeigt, Entscheide K1 a bis K4 a, Patrik S117; Baustufen freigegeben S118, B1 a; 16a gebaut)

Anlass: Wunsch Patrik S115 (§4h, „die Kaskade als Kette, in einer Art
Node-Editor, auch für die Effekte"). Vorgelegt in S117 mit zwei Skizzen aus
dem Zeichenwerkzeug; Patrik hat zu jeder der vier Fragen Option a genommen.
Ein ausdrückliches „Skizze gebilligt" gibt es nicht — vor dem Bau des
Creators (16c) noch einmal zeigen.

**Befund zum Unterbau der Effect Chain der Visuals** (Köpfe gelesen:
`EffectChain.hpp`, `MultiEffectPanel.hpp`; nicht der ganze Code): sie ist ein
Baum (`ChainTreeWidget`) mit Ziehen und Ablegen, kein Graph — eine Fläche mit
Knoten und Leitungen gibt es im Programm nirgends. Ihr Modell (Parametersätze
je Bild-Modul, Zeichnen mit OpenGL) ist für Ton nicht übertragbar; übertragbar
ist das Bedienmuster (aus einer Palette holen, per Ziehen umordnen, die Regler
des gewählten Bausteins daneben, Undo über denselben Weg).

**Entscheid K1 a — die Form: eine Reihe von Bausteinen.** Kein freier Graph
mit Leitungen (b), kein Baum wie im Panel Effect Chain (c). Verworfen b, weil
das Nebeneinander schon die Schichten leisten und jeder Effekt einen
Mix-Regler hat, und weil es eine neue Zeichenfläche, ein neues Rechenmodell
und den Umbau der gebilligten Schichten-Liste verlangte; eine Reihe ist ein
Graph ohne Abzweigung, b bleibt möglich. Verworfen c, weil im Creator die
Höhe knapp ist und eine waagrechte Reihe sich als Weg des Tons liest.

**Die Skizze als Beschreibung — Creator, je Schicht:** eine Zeile **Signal
path — Layer n "Name"**. Von links nach rechts Kästen, mit Pfeilen
verbunden: fest und grau **Source** (zweite Zeile: die Waveform, etwa
„Noise" oder „Sine ↓ 22 st"), dann die Bausteine — je ein Kasten mit Name und
einer Zeile Kurzwert („Filter / High-pass ×2.3", „Drive / 40 %", „Envelope /
Decay 210 ms") —, dann der Knopf **+ Add**, dann fest und grau **Level**
(„100 %"). Der gewählte Baustein trägt einen kräftigen Rand; **unter der
Reihe** stehen seine Regler (bei Filter: Type, Cutoff, Resonance) und drei
Knöpfe **← Move**, **Move →**, **Remove**. Ziehen ordnet um. Envelope ist
gestrichelt umrandet. Hinter Add: **Filter**, **Drive**, und grau **Envelope
— already in the path**.

**Die Skizze als Beschreibung — Fenster Clip effects:** dieselbe Zeile,
**Signal path — 2 clips: Beat (bar 21), Mel (bar 21)**: fest **Clip**
(„dry"), die Bausteine („Echo / 1/8 dotted · 35 %", „Distortion / Drive 30 %",
„Reverb / 1.8 s · 25 %"), **+ Add**, fest **Out** („Peak 0.62"). Sie ersetzt
die drei festen Gruppen und die Zeile „Order: Distortion, Echo, Reverb".

**Entscheid K2 a — die Bausteine einer Schicht:** **Source** (fest): alles,
was den Ton erzeugt — Waveform, Voices, Detune, Harmonics, Damping, die
Sample-Felder, Pitch sweep, Vibrato, dazu Transpose und Start offset.
**Filter** beliebig oft (Type, Cutoff, Resonance, Filter envelope — sie folgt
weiter der Hüllkurve der Schicht). **Drive** beliebig oft. **Envelope** genau
einmal, verschiebbar, nicht entfernbar. **Level** (fest). Eine alte Datei
öffnet als Filter → Drive → Envelope und klingt Wert für Wert wie bisher; ein
Filter mit Cutoff „open" und ein Drive mit 0 % erscheinen nicht als Baustein;
eine neue Schicht hat nur Envelope. Damit sind zwei der drei vorgemerkten
Drum-Bausteine (§4h) Stellungen der Reihe: zwei Filter (Clap), Envelope vor
Drive (Kick). Verworfen b (Envelope fest am Ende, Drive mit Haken „After
envelope" — die Reihe zeigte dann nicht, was gerechnet wird), c (auch Pitch
sweep und Vibrato als Bausteine — sie sind keine Stationen des Tons). Die
Gruppen Envelope und Filter des Creators fallen weg, Oscillator und Vibrato
werden zu den Reglern von Source. Die Schwingung aus sechs Rechtecken
(Hi-Hats) ist kein Glied der Kette, sondern eine Waveform — weiter offen,
nach Patriks Ohr.

**Entscheid K3 a — die Bausteine am Clip:** **Filter**, **Distortion**,
**Echo**, **Reverb**, jeder beliebig oft, in freier Reihenfolge. Der Filter
am Clip hat Type und Resonance wie an der Schicht, aber **Cutoff in Hertz**
(40 Hz bis 18 kHz) und keinen Filter envelope. An der Schicht gibt es Echo
und Reverb nicht; Drive (Schicht) und Distortion (Clip) bleiben zwei
Bausteine. Autotune käme später als weiterer Baustein am Clip. Verworfen b
(ein Satz für beide Stellen: Echo und Reverb je Schicht, Drive und Distortion
vereint — nicht gemessen, was ein Nachklang von bis zu acht Sekunden an jedem
vorgerechneten Ton kostet; nicht geprüft, ob ein alter Drive als Distortion
gleich klingt; lässt sich später aufsetzen), c (kein Filter am Clip). Der
Haken je Effekt bleibt als Haken am Baustein: ausgeschaltet steht er in der
Reihe und wird übersprungen. Copy, Paste und Reset gelten für die ganze
Reihe.

**Entscheid K4 a — die Obergrenze:** höchstens **acht** Bausteine je Reihe,
an Schicht und Clip gleich (`kEffectBlocksMax`); Envelope zählt mit,
ausgeschaltete auch. Ab sechs bricht die Reihe in eine zweite Zeile um; bei
acht ist Add grau („8 of 8"); eine Datei mit mehr wird nach dem achten
abgeschnitten. Grundlage: am Clip kostet Hall rund 1 ms je Sekunde Ton
(§4g, gemessen S113) — acht davon gerechnet unter 1 % eines Kerns; an der
Schicht ist nichts gemessen. Verworfen b (fünf und sechs, was in eine Zeile
passt), c (keine Grenze). Die vier Schichten je Instrument bleiben.

**Von Claude gesetzt, nicht entschieden:** der Name **Signal path** („Effect
Chain" heißt schon das Panel der Visuals); Source und Level fest an den
Enden; die Regler unter der Reihe; der Bereich von Cutoff am Clip; dass ein
Filter vor oder hinter Envelope kaum anders klingt, steht als Satz im
Handbuch.

**Baustufen — vorgelegt S117, freigegeben S118 (Entscheid Patrik B1 a: in
dieser Reihenfolge, die Drums erst, wenn Creator und Clip effects die Reihe
zeigen; verworfen b — Drums vorgezogen, mit gesperrtem Creator für Kick und
Clap —, c — nur 16a und 16b):**

| Stufe | Inhalt | Beleg |
|---|---|---|
| 16a | **Modell und Dateien, ohne Klang und ohne Fenster:** die Schicht trägt eine Reihe von Bausteinen statt der festen Felder für Filter und Drive; der Clip eine Reihe statt dreier fester Effekte. `.lvinst` Fassung 7, `.lvloop` Fassung 5; Fassungen davor lesen als die heutige Reihenfolge | jede mitgelieferte `.lvinst` und `.lvloop` liest zu derselben Reihe, die sie heute fest hat; Schreiben und Lesen ergeben dasselbe |
| 16b | **Der Klangerzeuger rechnet die Reihe:** an der Schicht für Schwingung, Rauschen und Sample; am Clip in freier Reihenfolge, mit dem Filter in Hertz | **vor dem Umbau** je mitgeliefertem Instrument und Beispiel-Loop die gerechneten Werte festhalten — danach dieselben Werte; Messung der Last: eine Schicht mit acht Bausteinen, ein Clip mit acht |
| 16c | **Creator:** die Zeile Signal path je Schicht, die Regler darunter, Add, Move, Remove, Ziehen; die Gruppen Envelope und Filter entfallen | die Skizze vorher noch einmal zeigen; das Bild aus dem Test ansehen; Ziehen mit Zeigerwechsel und Hinweis (Bedienung auffindbar) |
| 16d | **Fenster Clip effects:** die Zeile statt der drei Gruppen, Filter als vierter Baustein | davor **K5** entscheiden (unten); Bild aus dem Test |
| 16e | **Die Drums nachziehen und Abschluss:** Kick mit Drive hinter Envelope, Clap mit zwei Filtern — neu gegen das Kit gemessen, neue Hörproben; Benutzerhandbuch, Sichttest-Liste, voller Lauf | die Tabelle aus 11f mit den neuen Zahlen daneben |

**16a gebaut (S118) — Modell und Dateien.**

- **Schicht** (`loop/Instrument.hpp`): `series`, eine Liste aus
  `LayerFilter` (Art, Cutoff als Vielfaches des Grundtons, Filter envelope,
  Resonance), `LayerDrive` und `LayerEnvelope`. Die festen Felder für
  Filter und Drive gibt es nicht mehr; Attack, Decay, Sustain und Release
  bleiben an der Schicht, `LayerEnvelope` ist nur die Stelle. `sanitizeChain`:
  genau eine Envelope, höchstens `kEffectBlocksMax` (`loop/EffectBlocks.hpp`).
- **Clip** (`loop/Loop.hpp`): `ClipEffects::series`, eine Liste aus
  `ClipFilter` (neu: Art, Cutoff in Hertz, Resonance, Haken), `ClipDistortion`,
  `ClipEcho`, `ClipHall`. Ein Clip ohne Effekte hat eine leere Reihe.
- **`.lvinst` Fassung 7:** je Schicht die Liste `path` mit Einträgen
  `{"type": "filter", "filterType", "cutoff", "envelope", "resonance"}`,
  `{"type": "drive", "amount"}`, `{"type": "envelope"}`; die flachen Felder
  `drive`, `filterCutoff`, `filterEnvelope`, `filterType`, `filterResonance`
  entfallen. Eine Datei bis Fassung 6 liest sich als Filter, Drive, Envelope —
  ein Filter mit Cutoff 0 und ein Drive mit 0 werden kein Baustein.
- **`.lvloop` Fassung 5:** je Clip die Liste `path` mit Einträgen
  `{"type": "filter" | "distortion" | "echo" | "reverb", "on", …}` statt des
  Felds `effects`. Eine Datei bis Fassung 4 liest ihre `effects` als
  Distortion, Echo, Reverb; was dort nicht stand, wird kein Baustein. Einen
  unbekannten Baustein lässt das Programm weg und nennt ihn im Bericht
  („Unknown effect '…'").
- **Die mitgelieferten Dateien bleiben, wie sie sind** (Fassung 3 bis 6, 2
  bis 4); das Programm schreibt die neuen Fassungen erst beim Speichern.
- **Übergang bis 16b, 16c, 16d** (der Klangerzeuger seit 16b nicht mehr,
  siehe unten): Klangerzeuger, Creator und das Fenster Clip
  effects arbeiten noch mit dem **ersten** Baustein je Art in der alten Folge
  (`Layer::filter`, `drive`, `fetchFilter`, `fetchDrive`;
  `ClipEffects::value`, `hole`). Für jede Datei bis Fassung 6 und 4 ist das die
  ganze Reihe — sie klingt und zeigt sich wie bisher. Eine Reihe mit zwei
  Filtern oder einer anderen Folge wird gelesen, gespeichert und behalten,
  aber noch nicht so gerechnet und nicht gezeigt. Der Filter am Clip steht
  im Modell und in der Datei, gerechnet wird er ab 16b.
- **Beleg** (`test_LoopEffectBlocks.cpp`, fünf Fälle): jede der 55
  mitgelieferten `.lvinst` (113 Schichten, davon 48 mit Filter, 22 mit Drive)
  und jede der 34 `.lvloop` (210 Clips, davon 12 mit Effekten) liest zu der
  Reihe, die sie fest hatte; Schreiben und Lesen ergeben dasselbe.
- **Von Claude gesetzt, nicht entschieden:** die Namen in den Dateien (`path`,
  `type`, `amount`, `cutoff`, `envelope`, `resonance`); ein Baustein der
  Schicht hat keinen Haken zum Ausschalten; die Vorgabe des Filters am Clip
  (aus, Low-pass, 1000 Hz); eine `.lvloop` der Fassung 5 trägt das alte Feld
  `effects` nicht daneben — ein älteres LumiViz spielt ihre Clips ohne
  Effekte und meldet die neuere Fassung; im alten Creator bleibt ein Filter,
  dessen Cutoff auf „open" zurückgestellt wird, als Baustein in der Reihe.

**16b gebaut (S118) — der Klangerzeuger rechnet die Reihe.**

- **Schicht** (`Instrument.cpp`, `Series`): je Abtastwert läuft der Ton durch
  die Bausteine von vorn nach hinten — jeder Filter mit eigenem Gedächtnis
  (bei einer Aufnahme je Seite), Drive, und die Stelle, an der die Hüllkurve
  ihn formt. Filter envelope folgt weiter der Hüllkurve der Schicht, gleich
  wo der Filter steht. Ein offener Filter und ein Drive mit 0 kommen nicht
  vor. Damit gehen zwei Filter (Clap) und Drive hinter Envelope (Kick).
- **Clip** (`Effects.cpp`, `ClipEffectChain`): je Baustein der Reihe ein Glied,
  in ihrer Folge; ein ausgeschalteter wird übersprungen. Neu `FilterEffect`:
  Low-pass, High-pass, Band-pass zweiter Ordnung mit der Grenze in Hertz,
  Resonance wie am Filter der Schicht. Beim Wechsel des Programms gehört der
  erste Baustein einer Art zum ersten derselben Art davor, der zweite zum
  zweiten: wer einen Baustein verschiebt oder einen anderer Art dazusetzt,
  reißt keinen Nachklang ab.
- **Beleg, alte Dateien** (`test_LoopValues.cpp`): vor dem Umbau je
  mitgeliefertem Instrument drei Töne und je `.lvloop` ein Durchlauf durch
  den Klangerzeuger festgehalten — 199 Einträge, je Compiler eine Prüfsumme
  über jeden Abtastwert. Nach dem Umbau **199 von 199 Bit für Bit gleich**,
  unter Testing-MSVC und unter Release-clang. Die Zahlen (Abtastwerte,
  Spitze, Summe der Beträge) liegen als `werte/loop_werte.txt` neben den
  Tests und werden bei jedem Lauf auf ein Tausendstel verglichen; nach einer
  gewollten Änderung am Klang schreibt `LUMIVIZ_LOOP_VALUES_WRITE=1` sie
  neu (fällig mit 16e).
- **Messung der Last** (ein Rechner, je drei Läufe, der beste; die Taktprobe
  blieb gleich):

  | | Release-clang | Testing-MSVC |
  |---|---|---|
  | Schicht mit Filter, Drive, Envelope, je Sekunde Ton | 1,9 ms | 4,4 ms |
  | Schicht mit acht Bausteinen (vier Filter, drei Drive) | 3,7 ms | 9,5 ms |
  | Clip mit Distortion, Echo, Reverb, je Sekunde Ton | 1,7 ms (0,17 % eines Kerns) | 7,2 ms (0,72 %) |
  | Clip mit acht Reverb | 7,5 ms (0,75 %) | 45 ms (4,5 %) |
  | Clip mit acht Filtern | 1,6 ms (0,16 %) | 3,8 ms (0,38 %) |

  Ein Ton der Schicht wird vorab gerechnet, nicht im Ton-Thread; acht
  Bausteine kosten dort rund das Doppelte. Die Annahme aus K4 a (acht Reverb
  unter 1 % eines Kerns) hält im Release-Bau; im Testing-Bau sind es 4,5 %.
- **Von Claude gesetzt, nicht entschieden:** die Saite überspringt die Filter
  der Reihe weiter (sie hatte nie einen — sonst klängen alte Instrumente mit
  Saite und Cutoff anders), Drive und die Stelle der Envelope gelten für sie;
  steht ein Filter hinter der Envelope, werden die letzten 5 ms des Tons auf
  null geführt (er schwingt nach, wenn die Hüllkurve schon zu ist); der
  Low-pass am Clip rechnet auch ohne Resonance als Filter zweiter Ordnung
  (an der Schicht ist er dann der alte, flachere); der Clip klingt mit einem
  Filter um dessen Ausschwingen länger nach (bei 40 Hz und voller Resonance
  0,6 s).
- **Im Programm** ist davon nichts zu erreichen, bis Creator (16c) und Clip
  effects (16d) die Reihe zeigen; eine Datei mit einer anderen Reihe klingt
  aber schon so.

**16c gebaut (S118) — der Creator zeigt die Reihe. Skizze gebilligt (Patrik
S118, Entscheid S1 a), mit drei Ergänzungen:** Source und Level sind
anklickbar und zeigen ihre Regler unter der Reihe; ein neuer Baustein kommt
hinter den gewählten; beim Öffnen einer Schicht ist Source gewählt.
Verworfen b (Level, Transpose und Start offset fest über der Reihe), c
(Änderungen).

- **Die Zeile** ist ein eigenes Widget (`loop/SignalPath`): Kästen mit Name
  und Kurzwert, Pfeile, der Knopf + Add vor dem letzten Kasten. Es kennt
  weder Schicht noch Clip — das Fenster Clip effects benutzt es in 16d
  wieder. Jeder Kasten ist so breit wie sein Text; passt die Reihe nicht in
  die Breite, bricht sie um (im Fenster in seiner Mindestbreite stehen vier
  Kästen in einer Zeile, acht Bausteine brauchen drei).
- **Unter der Zeile** der Name des gewählten Kastens, bei einem Baustein
  **← Move**, **Move →**, **Remove** (bei Envelope grau), darunter nur seine
  Regler: Source — Transpose, Start offset, Oscillator, Vibrato; Filter —
  Type, Cutoff, Resonance, Filter envelope; Drive; Envelope — Attack bis
  Release; Level. Die Regler von Filter und Drive stellen den Baustein, der
  gewählt ist: zwei Filter haben je ihre Werte.
- **Ziehen** ordnet um, auch die Envelope: der Zeiger wird über einem
  Baustein zur offenen Hand, beim Ziehen zur geschlossenen, ein Strich zeigt
  den Platz; neben dem Titel steht „click a block · drag to move it“, jeder
  Kasten hat einen Tooltip.
- **Add:** ein Filter kommt als Low-pass mit Cutoff × 4, ein Drive mit 30 % —
  beide sind gleich zu hören. Bei acht steht „8 of 8“.
- **Die Gruppen Envelope und Filter** gibt es nicht mehr; einklappen lassen
  sich Oscillator und Vibrato (unter Source). Der Regler „Envelope“ des
  Filters heißt jetzt **Filter envelope**.
- **Bild aus dem Test** (`LUMIVIZ_CREATOR_PATH_IMAGE`) angesehen, zweimal
  nachgebessert: die Kurzwerte waren abgeschnitten („High-pass …“) — die
  Kästen richten sich jetzt nach ihrem Text; der gestrichelte Rand der
  Envelope war im dunklen Design nicht zu sehen.
- **Von Claude gesetzt, nicht entschieden:** die Vorgaben eines neuen
  Filters und Drive; der Hinweis steht neben dem Titel statt in einer eigenen
  Zeile (jede Zeile macht das Fenster höher); ein Filter mit Cutoff „open“
  und einer an einer Saite stehen matt in der Zeile („open“, „skipped“);
  Remove an der Envelope ist grau statt weg; Titel der Zeile mit dem Namen
  der Schicht in Anführungszeichen.

**Entscheid K5 a (Patrik S118, mit Skizze) — mehrere markierte Clips mit
verschiedenen Reihen:** haben alle markierten Clips dieselbe Folge von
Bausteinen (gleich viele, je Platz dieselbe Art), zeigt das Fenster sie
gemeinsam wie bisher („mixed", wo Werte abweichen). Sonst zeigt die Zeile die
Reihe **eines** Clips, wählbar unter **Showing**; Regler, Add, Move und
Remove gelten für alle markierten Clips mit derselben Folge. Ein Hinweis
nennt, wie viele das sind und welche bleiben, wie sie sind. **Use this path
for all** setzt die gezeigte Reihe mit ihren Werten auf alle markierten
Clips. Copy, Paste und Reset gelten weiter für alle. Verworfen b (bei
verschiedenen Reihen nur angleichen), c (jede Änderung gleicht an — ein Dreh
am Regler ersetzte die Effekte anderer Clips ohne Warnung), d (nach Art
zuordnen: ein Regler am ersten Echo stellt in jedem Clip dessen erstes Echo —
dem alten Gebrauch am nächsten, aber die Zeile zeigte für einen Teil der
Clips eine Folge, die sie nicht haben; kippt dorthin, wenn Patrik oft viele
Clips mit verschiedenen Effekten zugleich nachzieht). Das trifft auch alte
Loops: ein Clip nur mit Echo und einer nur mit Reverb haben verschiedene
Reihen.

**Die Skizze als Beschreibung — Clip effects bei verschiedenen Reihen:** im
Kopf rechts **Showing** mit einer Auswahl der markierten Clips („Beat (bar
21)"); darunter ein Kasten mit dem Hinweis und rechts darin der Knopf **Use
this path for all 3**; darunter die Zeile des gezeigten Clips. Bei gleicher
Folge fehlen Showing und der Hinweis.

**16d gebaut (S118) — das Fenster Clip effects zeigt die Reihe.**

- **Die Zeile** (`SignalPath`, wie im Creator): fest **Clip** („dry"), die
  Bausteine mit Kurzwert („1/8 dotted · 35 %", „1.8 s · 25 %", „Low-pass
  800 Hz", „Drive 30 %"), **+ Add**, fest **Out** („Peak 0.62"). Sie ersetzt
  die drei festen Gruppen und die Zeile „Order: …".
- **Unter der Zeile** der gewählte Baustein: sein Haken mit seinem Namen
  (aus: er steht grau in der Zeile und wird übersprungen), **← Move**,
  **Move →**, **Remove**, darunter seine Regler — je Art eine Seite, das
  Fenster ist so hoch wie die höchste und springt beim Wechsel nicht.
- **Filter** als vierter Baustein: Type, Cutoff (40 Hz bis 18 kHz, der
  Schieber geht gleichmäßig in Oktaven), Resonance.
- **Add** holt einen Baustein eingeschaltet, mit seinen Vorgaben, hinter den
  gewählten.
- **K5 a:** Showing, der Hinweis und Use this path for all, wie entschieden.
  Der Kurzwert eines Kastens sagt, welcher Teil abweicht („mixed · 35 %").
- **Abweichung im Kasten (S119; Befund Patrik zu X5 mit drei Bildern,
  Entscheid X5 a):** der Kurzwert zeigt nur zwei Werte (beim Echo Time und
  Mix) — wich Feedback oder Damping ab, sah man es erst am Regler des
  gewählten Bausteins. Jetzt: weicht **irgendein** Wert des Bausteins unter
  den Clips mit derselben Folge ab (auch an/aus), steht vor dem Kurzwert
  „≠" (`PathBox::deviates`), und der Tooltip nennt die Regler, wie sie im
  Fenster heißen: „Differs between the clips: Feedback, Damping". Verworfen
  b (nur die Farbe), c („· mixed" anhängen).
  **Die Fläche trägt die Farbe (Vorschlag Patrik, X5b):** der Kasten ist
  bernsteinfarben getönt (`SignalPath::deviationArea`: sein Grund, zu 22 %
  im Ton `deviationColor`), der Rand bleibt frei für die Wahl — die Tönung ist
  auch am gewählten Kasten zu sehen. Zuerst gebaut und im Bild verglichen:
  ein bernsteinfarbener Rand am nicht gewählten Kasten; er sagte am gewählten
  nichts. **Der Kurzwert muss auf der Fläche sauber zu lesen sein (Patrik):**
  er steht in `deviationText`, einem hellen Bernstein im dunklen Design und
  einem dunklen im hellen; der Test misst den Abstand der Helligkeiten nach
  WCAG und verlangt 7 zu 1 (gemessen 7,3 dunkel, 8,1 hell, 7,1 mit den Farben
  des Testlaufs). Von Claude gesetzt: die Töne, die 22 %, die Schwelle 7 zu 1,
  „On/off" als Name für den Haken. Das Bild aus dem Test angesehen; das helle
  Design nur gerechnet, nicht im Bild.
- **Reset** entfernt jetzt die Bausteine (vorher: alle drei aus, Werte auf
  Vorgabe) — ein Clip ohne Effekte hat eine leere Reihe.
- **Bild aus dem Test** (`LUMIVIZ_CLIP_EFFECTS_IMAGE`) angesehen und
  nachgebessert: der umbrochene Hinweis war abgeschnitten (jetzt zwei feste
  Zeilen: „2 of 3 clips have this path." / „Not changed from here: …"), der
  Kopf war gekürzt (jetzt kürzt die Liste der Namen), ein Kasten zeigte nur
  „mixed".
- **Von Claude gesetzt, nicht entschieden:** der Wortlaut des Hinweises;
  der Kurzwert je Baustein; die Mindestbreite des Fensters (520); andere
  Clips markieren wählt den ersten Baustein des ersten Clips; die Spitze
  steht im Kopf und im Kasten Out; Copy merkt den gezeigten Clip.

**16e gebaut (S118) — die Drums nachgezogen.**

- **Kick** (`drum_kick`, `.lvinst` Fassung 7): die Schicht Body mit der Reihe
  **Envelope → Drive 19 %** statt Drive → Envelope. Der Verzerrer wirkt damit
  auf den Ton, wie die Hüllkurve ihn formt: hart am Anschlag, und er lässt mit
  dem Ton nach — wie das `tanh(1,5 · Audio)` des Kits (8 · 0,19 ≈ 1,5). Sweep
  time 105 ms statt 80 (das Dreifache der 35 ms des Kits).
- **Clap** (`drum_clap`, Fassung 7): jede der vier Schichten mit der Reihe
  **High-pass ×2,0 → Band-pass ×4,6 (Resonance 19 %) → Envelope → Drive 40 %**
  statt eines Bandpasses um 1,7 kHz. Von C4 aus sind das 520 Hz und 1,2 kHz
  mit Güte 1,2 — die beiden Filter des Kits. Drive hebt weiter den Pegel,
  jetzt hinter der Envelope; der Ausklang hat Decay 190 ms statt 210, weil
  Drive ihn länger hält.
- Tom, Snare und die Hi-Hats sind unverändert (Fassung 6). Die **Schwingung
  aus sechs Rechtecken** für die Hi-Hats ist kein Baustein der Reihe und
  bleibt offen, nach Patriks Ohr.
- **Gegen das Kit gemessen, nicht gehört** — dieselbe Messung wie in 11f
  (§4h), die alten Zahlen daneben:

  | | Hüllkurve | Bänder, mittel / größter | klingt (Kit / Instrument) | Spitze |
  |---|---|---|---|---|
  | Kick, 11f | 0,91 | 4,9 / 15,2 dB | 439 / 360 ms | 0,57 |
  | **Kick, 16e** | 0,83 (in Stücken von 25 ms: 1,00) | **0,9 / 1,6 dB** | 439 / 457 ms | 0,58 |
  | Clap, 11f | 0,97 | 4,7 / 12,5 dB | 200 / 186 ms | 0,42 |
  | **Clap, 16e** | 0,97 | **1,1 / 3,5 dB** | 200 / 198 ms | 0,43 |

  Die Hüllkurve des Kick ist in Stücken von 2 ms schlechter geworden: ein
  Stück ist kürzer als eine Schwingung von 45 Hz, der Wert folgt dann der
  Phase (§4h, Rechenversuch) — mit der längeren Sweep time liegt sie anders.
  In Stücken von 25 ms sind es 0,997.
- **Aus Reihen gewählt:** Kick 42 Varianten (Release, Drive, Sweep time, Drive
  vor und hinter der Envelope), Clap 173 (Hochpass, Bandpass, Resonance,
  Drive ohne, davor, dahinter, die Länge des Ausklangs). Der Clap ohne Drive
  liegt in den Bändern gleich gut (1,0 / 2,9 dB), ist aber halb so laut
  (Spitze 0,21) — genommen ist der mit Drive.
- **Die festgehaltenen Werte** (`werte/loop_werte.txt`) sind für Kick und Clap
  neu geschrieben: sechs von 199 Einträgen, die übrigen 193 sind Bit für Bit
  geblieben. Die mitgelieferten Loops spielen weiter das Kit.
- **Hörproben:** `.claude/handover/hoerproben_16e/` — je Klang
  `vergleich_<klang>.wav` (zweimal das Kit, zweimal das Instrument) und für
  Kick und Clap `alt_neu_<klang>.wav` (zweimal 11f, zweimal 16e).
- **Von Claude gesetzt, nicht entschieden:** welche Variante genommen ist
  (nach den Zahlen); der Clap mit Drive um des Pegels willen; der Klick des
  Kick bleibt ohne Drive.

**Offen, vor dem jeweiligen Schritt zu entscheiden:**
- **Die Hi-Hat-Schwingung** und ob die gerechneten Drums so laut sein sollen
  wie das Kit — nach Patriks Ohr (Liste 10, U64, U65).
- **K5 d** (Clips mit verschiedenen Effekten doch zusammen stellen) — nach
  Patriks Gebrauch (Liste 10, U69).

---

## 4k. Ein Sample bearbeiten: Edit... im Creator (Stufe 17 — Skizze gebilligt, Entscheide M1 a, M2 b, M2b a, M3 a, M4 a, Patrik S119; gebaut)

Wunsch Patrik (S118): an einer Sample-Schicht ein bestehendes Sample öffnen
wie nach einer Aufnahme, zuschneiden, speichern; Mitgeliefertes ist
schreibgeschützt.

**Entscheide (Patrik S119):**
- **M1 a — was der Knopf öffnet:** was die Schicht gerade spielt, gleich
  welcher Art. Ein eigenes Sample (`user:<name>`) lässt sich bearbeiten und
  speichern. Ein Klang des Kits (`kit:<name>`) und eine Tondatei an freiem Ort
  sind schreibgeschützt: das Ergebnis kommt unter einem neuen Namen zu den
  eigenen Samples, das Original bleibt. Verworfen b (freie Datei grau), c (nur
  eigene) — über **Edit sound...** im Drum-Editor nennt eine Sample-Schicht
  meist einen Klang des Kits, dort wäre der Knopf grau.
- **M2 b — überschreiben oder kopieren:** zwei Knöpfe wie beim Instrument.
  **Save** überschreibt das eigene Sample, **Save as...** fragt nach einem
  Namen und kopiert. Verworfen a (der Name im Feld entscheidet), c (immer eine
  Kopie).
- **M2b a — nach einer frischen Aufnahme:** das Fenster sieht in beiden
  Zuständen gleich aus. Das Feld für den Namen und **Save and use** entfallen;
  unten stehen **Cancel**, **Save as...**, **Save**. Nach einer Aufnahme ist
  Save grau. Dass der Name im Feld still entschied, ob etwas ersetzt wird, hat
  Patrik gestört. Verworfen b (die Aufnahme bleibt, wie sie ist).
- **M3 a — was das Sample schon spielt:** alles, was es nennt, spielt die neue
  Fassung (wie bisher beim Ersetzen, `saveRecording`). Die Rückfrage von
  Save nennt die eigenen Instrumente, die es spielen. In der Schicht, aus der
  das Fenster geöffnet wurde, wird **Sample start** um das vorn
  Weggeschnittene zurückgenommen (nicht unter null); andere Instrumente
  bleiben. Verworfen b (allgemeine Rückfrage, Sample start bleibt), c (Sample
  start in allen eigenen Instrumenten nachziehen — Save schriebe Dateien, die
  nicht offen sind).
- **M4 a — die Namen:** der Knopf heißt **Edit...**, das Fenster **Edit sample
  – <Name>**, über Record... geöffnet weiter **Record sample**. Input, Pegel,
  Record und Stop bleiben im Bearbeiten-Zustand. Verworfen b (Trim..., ohne
  Record), c (Edit sample...).

**Die Skizze als Beschreibung (gebilligt, S2 a):**

*Im Creator,* Zeile Sample einer Sample-Schicht: der Name der Datei (grau),
dann **File...**, **Record...**, **Edit...**. Edit... ist grau, solange die
Schicht kein Sample nennt oder seine Daten nicht geladen sind. Tooltip: „Trim
the sample this layer plays and save it".

*Das Fenster,* von oben nach unten:
1. Titel **Edit sample – <Name>** (der Titel des Samples, bei einer Datei ihr
   Name).
2. **Input** mit der Auswahl der Eingänge und dem Pegel, wie bisher.
3. **Record**, **Stop**, daneben statt „… recorded · up to 30 s" die Länge und
   die Herkunft: „0.84 s · My samples", „0.44 s · Built-in, read-only",
   „1.20 s · File, read-only".
4. Das Bild des Samples mit den zwei Griffen; beim Öffnen stehen sie an beiden
   Enden. Das Graue fällt beim Speichern weg.
5. **Play**, **Repeat**, daneben der Ausschnitt in Sekunden.
6. **Trim silence at both ends** und **Normalize level** — beim Öffnen eines
   bestehenden Samples beide aus, damit Öffnen und Speichern nichts ändert.
   Nach einer Aufnahme ist Trim silence an, wie bisher.
7. Rechts unten **Cancel**, **Save as...**, **Save**.

*Save* ist an, wenn ein eigenes Sample offen ist. Es fragt: „Replace %1? What
you cut away is gone." und, wenn eigene Instrumente das Sample spielen, „Used
by: Table Kit, Knock Bass and 2 more — they will play the new version." Die
Datei wird `<name>.wav` (48 kHz, 16 Bit), auch wenn sie vorher eine andere
Endung trug.

*Save as...* öffnet einen kleinen Dialog mit dem Namen — vorgeschlagen der
erste freie („kick 2", nach einer Aufnahme „Recording 2") — und nimmt keinen
Namen an, den es unter den eigenen Samples schon gibt. Danach spielt die
Schicht das neue Sample.

*Record im Bearbeiten-Zustand* ersetzt das Bild durch die neue Aufnahme; der
Name im Titel bleibt, Save schreibt sie unter diesem Namen.

*Schließen mit ungespeicherter Änderung* fragt wie heute nach einer Aufnahme
(„The recording is not saved. Discard it?"), im Bearbeiten-Zustand mit „Your
changes are not saved. Discard them?".

**Von Claude gesetzt, in der Skizze genannt und nicht beanstandet:** die Folge
Cancel, Save as..., Save; die Griffe beim Öffnen an den Enden; Edit... nimmt
nur Samples bis 30 Sekunden (`RecordingWindow::kMaxSeconds`) und
meldet sonst „This file is longer than 30 s. Edit... works on samples up to
30 s.". **Gesetzt, nicht gezeigt:** der Wortlaut der Rückfrage beim Schließen;
die Herkunft in der Zeile neben Record.

**Grenzen:** die Liste „Used by" kennt die eigenen Instrumente (ihr Ordner
ist bekannt), nicht Loops an freiem Ort, deren Drum-Spur das Sample nennt.
Eine Drum-Spur trägt keinen eigenen Einsatz (`Track` in `Loop.hpp`) — dort ist
nichts nachzuziehen.

**Baustufen (freigegeben S119, B2 a — Beginn nach Patriks Sichttest):**
- **17a — das Fenster (gebaut, S119):** `RecordingWindow::edit` öffnet
  ein Sample mit seiner Nennung und seinen Daten; **Save** (`save`) und
  **Save as...** (`saveAs`, mit einem kleinen Dialog) statt Namensfeld
  und Save and use; die Zeile mit Länge und Herkunft; die Rückfragen
  (`replacePrompt`); im Kern `ownInstrumentsWithSample` und
  `suggestCopyTitle`. Das Signal `saved` trägt jetzt mit, wie viel
  vorn weggeschnitten ist (für 17b). Im Einzelnen:
  - **Geblendet wird nur, wo geschnitten ist.** Nach einer Aufnahme blendet
    der Ausschnitt an beiden Enden 2 ms (wie bisher). An einem geöffneten
    Sample bleibt ein Ende, dessen Griff am Rand steht, ungeblendet
    (`Fades`, `cutOut`) — sonst verlöre ein Schlag aus dem Kit beim
    Kürzen hinten seinen Anschlag vorn. Öffnen und Speichern ohne Änderung
    gibt dieselben Abtastwerte (bis auf das Schreiben in 16 Bit).
  - **Über einem geöffneten Sample aufgenommen:** bei einem eigenen bleibt es
    offen, Save schreibt die Aufnahme unter seinem Namen und fragt „Replace
    %1 with the new recording?"; bei Kit und Datei wird das Fenster wieder
    Record sample, ohne Namen.
  - **Save as... nimmt keinen vergebenen Namen** — der Dialog sagt „My
    samples already holds %1 — choose another name", sein Save ist grau. Der
    Dialog Save instrument fragt an dieser Stelle „Replace it?"; in der
    Vorlage zu M2b stand irrtümlich, er weigere sich.
  - **Folge für den Drum-Editor:** dort gibt es Record sample..., aber kein
    Edit.... Ein vorhandenes eigenes Sample lässt sich von dort aus nicht
    mehr ersetzen (früher über denselben Namen im Feld) — nur über Edit... im
    Creator (17b).
  - **Von Claude gesetzt, nicht vorgelegt:** die Blenden-Regel; die Sätze im
    Dialog Save sample as („Built-in sounds stay as they are. This saves a
    copy to My samples and uses it." und zwei Geschwister); die Tooltips an
    Save; in „Used by" höchstens drei Titel beim Namen; die Länge in der
    Zeile mit zwei Stellen.
  - Tests: `test_LoopRecordingWindow` umgestellt, ein Fall mit fünf Teilen
    neu (`LUMIVIZ_EDIT_SAMPLE_IMAGE` legt zwei Bilder ab);
    `test_LoopDrumEditor`, `test_LoopInstrumentEditor` umgestellt. **Im
    Programm:** Record... zeigt die neuen Knöpfe; Edit... gibt es noch nicht.
- **17b — der Creator (gebaut, S119):** der Knopf **Edit...** neben File...
  und Record... (`openEditing`), grau ohne geladenes Sample; er gibt dem
  Fenster das Sample der gewählten Schicht, Record... läuft über dasselbe
  Fenster. Nach Save oder Save as... spielt die Schicht das Ergebnis
  (`applySample`), **Sample start** rückt um das vorn Weggeschnittene
  zurück, nicht unter null. Ein Sample über 30 Sekunden öffnet Edit... nicht
  und meldet „This sample is longer than 30 s. Edit... works on samples up to
  30 s." (`editObstacle`; in der Skizze „This file…" — es trifft auch
  eigene Samples).
  - **Von Claude gesetzt, über M3 a hinaus:** auch **Loop from** und **Loop
    to** rücken mit — sie sind Stellen im Sample wie Sample start; ist die
    Schleife ganz weggeschnitten, geht Sustain loop aus. Und: unter demselben
    Namen **neu aufgenommen** gehen Sample start und Schleife auf null wie
    bei jedem anderen neuen Sample (bisher blieben sie in diesem einen Fall
    stehen).
  - Mitgezogen wird nur, wenn die gewählte Schicht beim Speichern noch das
    Sample spielt, für das Edit... gedrückt wurde; sonst gilt das Ergebnis
    als anderer Klang und beginnt von vorn.
  - Tests: `test_LoopInstrumentEditor.cpp`, im Fall zur Sample-Schicht — der
    Knopf, Save mit Sample start und Schleife, Save as... als Kopie, ein
    Klang des Kits, Record... nach Edit..., über 30 Sekunden, ohne Sample.
    **Im Programm ungesehen.**
- **17c — Abschluss (gemacht, S119):** Benutzerhandbuch 1.148.0 (§16: Edit...
  in der Tabelle der Sample-Schicht, „Ein Sample bearbeiten" mit der Tabelle
  je Herkunft, Record sample ohne Namensfeld, der Drum-Editor); die Liste
  `Sichttest_Composer_10_Loop.md` (lokal): Abschnitt **D** (D0 bis D10), U72
  bis U75, R1, R6, R7 neu gefasst; voller Lauf 1153 / 1153, 0 Skips
  (Testing-MSVC). **Stufe 17 ist gebaut — im Programm ungesehen.**

## 4l. Mitgelieferte Samples und Kits (S123 — Entscheide 1 a, 2 a, 3 a, Patrik S123)

Anlass: Patriks Wunsch nach mehr Vorlagen — Samples aus freien Quellen (auch
Stimmen), Instrumente daraus, ein Drumkit aus zusätzlichen Drums, Loops.

| Entscheid | Inhalt |
|---|---|
| **1 a** | Mitgelieferte Samples liegen unter `asset/loop/samples/` und heißen im Loop **`lib:<name>`** — dritte Art neben `kit:` und `user:`. In der Klangliste des Drum-Editors und im Sample-Menü des Creators eine eigene Gruppe **Samples** zwischen Kit und My samples. Schreibgeschützt wie das Kit. Verworfen: b — die Samples unter `kit:` (Stimmen stünden zwischen Kick und Snare); c — keine mitgelieferten Samples. |
| **2 a** | Nur CC0, CC BY und gemeinfreie Aufnahmen mit direktem Download; je Datei Quelle, Urheber und Lizenz in `samples/CREDITS.md`, die mit neben die Exe geht. Vocals aus Freesound lädt Patrik selbst (Konto nötig). Verworfen: b — nur CC0. |
| **3 a** | Ein **Kit wird eine eigene Einheit** (mehrere Kits, je eine Datei mit Namen und Klängen; im Drum-Editor füllt die Wahl die Spuren); neue Drum-Klänge entstehen dafür. Skizze vorher. Verworfen: b — nur mehr einzelne Klänge. |

**Gebaut (S123):** `isLibrarySound`, `isBundledSound` (`loop/Loop.hpp`);
`libraryFolder`, `librarySounds`, `soundFile` kennt `lib:` (`loop/Kit.hpp`);
`sampleFile` und `sampleTitle` kennen `lib:` (`loop/Sample.hpp`); die Datei
nennt ein mitgeliefertes Sample beim Namen, nie als Pfad; ein fehlendes steht
im Bericht als „Sample not found: lib:<name>". Die Gruppe **Samples** im
Drum-Editor (`DrumEditor::fuelleKlang`) und im Menü **File...** des Creators;
dort steht hinter dem Namen „· built-in". Das Fenster Edit sample behandelt
`lib:` wie das Kit (Herkunft Mitgeliefert: eine Kopie geht zu My samples).
Achtunddreißig Samples aus der OLPC-Sammlung (CC BY 3.0); Instrumente daraus
und die Loops: `asset/loop/README.md`, Abschnitt S123. Keine neue Fassung der
`.lvloop` oder `.lvinst`: `lib:` ist ein Wert in Feldern, die es gibt — ein
älteres LumiViz meldet das Sample als nicht gefunden.

### Die Skizze der Kits (gezeigt S123, noch nicht gebilligt)

Mit dem Zeichenwerkzeug gezeigt; hier als Beschreibung:

- **Drum-Editor, Kopfzeile:** rechts neben dem Namen des Musters ein Knopf
  **Kit: <Name> ▾**, daneben Add track.
- **Das Menü des Knopfs:** Abschnitt *Built-in kits* (Classic, 808, 909 House,
  Electro, Hand drums, Beatbox, Lo-fi; das gewählte mit Haken), Abschnitt *My
  kits*, Trennlinie, **Save as kit...**, **Edit kits...**.
- **Spuren:** links vor der Auswahl Sound ein Etikett **Role** (kick, snare,
  clap, hat, open hat …).
- **Zeile unter dem Raster:** „Switching the kit keeps the steps: each track
  takes the sound of its role from the new kit. Tracks without a match keep
  their sound."

### Die Entscheide zu den Kits (Patrik S123)

| Entscheid | Inhalt |
|---|---|
| **K1 a** | Jede Drum-Spur trägt eine **Rolle**. Bei alten Loops geraten aus dem Klang (`kit:kick`, `lib:snare_909`, `drum_ride`) und dem Namen der Spur; per Klick auf das Etikett änderbar. Ein Kit nennt je Rolle einen Klang. Verworfen: der Reihe nach (b), alle Spuren ersetzen (c). |
| **K2 a** | Eine Spur, deren Rolle das Kit nicht hat, behält ihren Klang (Etikett „not in kit"). Rollen des Kits ohne Spur werden nicht angelegt, stehen aber oben in **Add track** („Clap — from 808"). Verworfen: fehlende Rollen gleich anhängen (b), Spuren stummschalten (c). |
| **K3 a** | Datei **`.lvkit`** (JSON: Titel, Beschreibung, Rollen); je Rolle ein Klang jeder Art, die eine Spur kennt, dazu Volume und Pan; ein Wechsel übernimmt alle drei. Mitgeliefert unter `asset/loop/kits`, eigene im Benutzerordner unter `kits` (mit Export und Import). Verworfen: nur Klänge (b), Kit als Muster in einer `.lvloop` (c). |
| **K4 a** | Ein Drum-Muster trägt das freiwillige Feld `kit` (ohne neue Fassung der `.lvloop`); der Knopf zeigt „Kit: 808", nach einer Änderung von Hand „Kit: 808 (changed)", ohne Feld „Kit ▾". Verworfen: kein Gedächtnis (b). |
| **K5 a** | Feste Rollen, nummeriert mehrfach: kick, snare, clap, rim, hat, open hat, ride, crash, tom (tom 1, tom 2 …), perc (perc 1, perc 2 …), fx. Fehlt die Nummer im neuen Kit, nimmt die Spur die höchste vorhandene derselben Rolle, sonst K2 a. Verworfen: jede Rolle einmal (b), freie Namen (c). |
| **K6 a, K6b a, K6c a** | Vierzehn mitgelieferte Kits. Sofort aus vorhandenen Klängen: Classic, 808, 909 House, Electro, Hand drums, Beatbox, Lo-fi, Reggae, Reggaeton, Strange (Inhalt je Rolle: Tabelle unten). Im zweiten Schritt aus akustischen Aufnahmen (CC BY 4.0, DrumGizmo; Downloads vorher zur Freigabe): Rock'n'Roll und Hardrock aus dem **DRSKit**, Heavy Metal aus dem **CrocellKit**. **Jazz Brushes**: Kick, Ride, Hi-Hat leise aus dem DRSKit, die Besen gerechnet (`drum_brush_sweep`, `drum_brush_tap`, `drum_brush_slap`); ein Paket mit Besen-Aufnahmen kann sie später ersetzen, wenn seine Lizenz CC0 oder CC BY ist. Dazu ein Loop „Brush Swing". Inhalt: Tabelle unten. |
| **K7 a** | **Edit kits...** öffnet das Fenster **Kits**. |
| **K8 a** | Die Skizze des Fensters Kits ist gebilligt (unten). |
| **K10 a** | (S124, Anlass: ein Kit auf einem leeren Muster tat sichtbar nichts) Im Menü des Knopfs Kit zwei Haken, die das Programm merkt, beide zuerst an: **Add all roles of the kit** (Rollen des Kits ohne Spur werden Spuren mit leeren Schritten, an ihrem Platz in der Reihenfolge des Kits) und **Remove empty tracks the kit doesn't have** (eine Spur, deren Rolle das Kit nicht hat und die keinen gesetzten Schritt trägt, fällt weg; Spuren ohne Rolle bleiben immer). Ein Schritt für Undo. Ändert K2 a: mit den Haken aus gilt K2 a weiter. Verworfen: ein Dialog bei jedem Wechsel (b), fest ohne Wahl (c). |
| **K11 a** | Eine Spur, deren Rolle das Kit nicht hat, trägt im Etikett Role ein * in der Hinweisfarbe (die des ≠ in Signal path) statt der Durchstreichung; eine Zeile unter dem Raster sagt „* not in the kit <Kit> — the track keeps its own sound". Verworfen: * und Durchstreichung (b), wie bisher (c). |

### Der Inhalt der mitgelieferten Kits (K6 a, K6b a, K6c a)

Volume nach Messung angeglichen (gleiche Lautheit je Rolle über die Kits);
Pan: Hats leicht rechts, Toms und Percussion verteilt, sonst Mitte. Nach
Rechnung gesetzt, nicht gehört.

| Kit | kick | snare | clap / rim | hat | open hat | weitere |
|---|---|---|---|---|---|---|
| Classic | `kit:kick` | `kit:snare` | clap `kit:clap` | `kit:hat_closed` | `kit:hat_open` | tom 1 `kit:tom` |
| 808 | `drum_kick_808` | `lib:snare_808` | clap `drum_clap` | `lib:hat_808_closed` | `drum_hat_open` | tom 1 `drum_tom_low`, tom 2 `drum_tom_high`, crash `drum_crash` |
| 909 House | `lib:kick_909` | `lib:snare_909` | clap `lib:clap_707` | `drum_hat_closed` | `lib:hat_707_open` | ride `drum_ride`, crash `drum_crash`, perc 1 `lib:tambourine` |
| Electro | `drum_kick_punch` | `drum_snare_fat` | clap `drum_clap_stack` | `drum_hat_shake` | `drum_hat_open` | tom 1 `drum_tom_low`, tom 2 `drum_tom_high`, crash `drum_crash` |
| Hand drums | `lib:djembe_low` | `lib:djembe_slap` | — | `drum_shaker` | `lib:tambourine` | perc 1 `lib:conga_high`, perc 2 `lib:darbuka_doom`, perc 3 `lib:darbuka_tak` |
| Beatbox | `drum_beatbox_kick` | `lib:beatbox_snare` | — | `lib:beatbox_hat_closed` | `lib:beatbox_hat_open` | fx `lib:voice_male_hey` |
| Lo-fi | `lib:kick_deep` | `lib:snare_808` | rim `lib:rim`, clap `lib:snap` | `lib:hat_808_closed` | `drum_hat_open` | perc 1 `lib:tambourine` |
| Reggae | `drum_kick` | `kit:snare` | rim `lib:rim` | `lib:hat_808_closed` | `drum_hat_open` | perc 1 `lib:tambourine`, tom 1 `drum_tom_high` |
| Reggaeton | `drum_kick_808` | `lib:snare_808` | clap `lib:clap_707` | `drum_hat_closed` | `lib:hat_707_open` | perc 1 `lib:conga_high`, perc 2 `lib:rim` |
| Strange | `drum_beatbox_kick` | `lib:snap` | — | `lib:beatbox_hat_closed` | `drum_crash` (kurz) | perc 1 `shape_cat`, perc 2 `lib:voice_female_gliss`, fx `lib:voice_male_hey`, tom 1 `shape_atom_bell` (tief) |
| Rock'n'Roll | DRSKit | DRSKit | rim DRSKit (Cross-Stick) | DRSKit | DRSKit | tom 1–3, ride, crash DRSKit |
| Hardrock | DRSKit, volle Stärke | DRSKit, volle Stärke | — | DRSKit | DRSKit | tom 1–3, ride, crash 1–2 DRSKit |
| Heavy Metal | CrocellKit (Doppelpedal: kick 1, kick 2) | CrocellKit | — | CrocellKit | CrocellKit | tom 1–4, ride, crash 1–3, fx China, perc Splash |
| Jazz Brushes | DRSKit leise | `drum_brush_tap`, Akzent `drum_brush_slap` | — | DRSKit (Fuß) | — | perc 1 `drum_brush_sweep`, ride DRSKit leise |

Im Hand-drums-Kit tragen kick und snare den tiefsten und den hellsten
Schlag, damit ein Beat beim Wechsel seinen Puls behält; im Reggae-Kit stehen
Kick und Rim zusammen auf der Drei (One Drop).

### Wie 21a gebaut ist (S123)

- **`loop/DrumKit.hpp`:** `roleKinds`, `readRole` und `roleText` (tom und
  perc immer mit Nummer, die anderen ab der zweiten); `guessRoleKind` sucht in
  den Wörtern von Instrument, Klang, dann Name (von Claude gesetzt: Wortlisten
  wie „hat, hh, hihat", „shaker, conga, djembe, …"; open + hat ist open hat;
  snap ist clap); `guessRoles` nummeriert je Art weiter, Toms von tief nach
  hoch (low, floor vor high). `DrumKit::fuer` folgt K5 a. `applyKit` rät
  erst, setzt dann Klang, Instrument mit Note und Length, Volume und Pan; ein
  Kit ohne Klang neben einem Instrument lässt den alten Klang der Spur stehen
  (für ein älteres Programm). `deviates` vergleicht genau diese Felder.
- **Die Datei `.lvkit`:** `format` `lumiviz-kit`, `version` 1, `title`,
  `description`, `roles` (je `role`, `sound`, bei einem Instrument
  `instrument`, `note`, `length`, dazu `volume`, `pan`); Pfade wie in der
  `.lvloop` relativ zum Ordner der Datei; unbekannte und doppelte Rollen fallen
  beim Lesen weg.
- **Die `.lvloop`:** `role` an der Spur und `kit` am Muster, beide nur, wenn
  gesetzt — keine neue Fassung. Geraten wird nicht beim Laden, sondern erst
  beim Kitwechsel: eine alte Datei liest sich gleich wie vorher.
- **Volume der zehn Kits:** gemessen (Effektivwert der ersten 300 ms bei
  Volume 1, `test_LoopKits.cpp` mit `LUMIVIZ_KIT_PEGEL=1`), auf ein Ziel je
  Rolle gebracht (`ZIEL_DB` in `make_kits.py`, von Claude gesetzt); danach
  liegen die Kits je Rolle auf 0,5 dB beieinander, ausgenommen der Snap als
  Snare in Strange (4,9 dB darunter — er ist zu leise für das Ziel). Die
  Reihenfolge im Menü ist die nach Titel.

### Wie 21b gebaut ist (S123)

- **Kopf des Drum-Editors:** rechts der Knopf **Kit** (`drumKit`, ein Knopf
  mit Menü — ein Werkzeugknopf legte seinen Pfeil über den Text); er zeigt
  „Kit", „Kit: <Titel>", „Kit: <Titel> (changed)" oder „Kit: <Nennung> (not
  found)". Das Menü entsteht beim Aufklappen: *Built-in kits* und *My kits*
  (das gewählte mit Haken, die Beschreibung als Tooltip), **Save as kit...**
  (fragt nach dem Namen; ist er vergeben, ob ersetzt wird), **Edit kits...**
  grau bis 21c.
- **Die Zeile darunter** (`drumKitMessage`) sagt nach einem Wechsel, wie viele
  Spuren einen Klang bekamen, welche Rollen das Kit nicht hat und was Add track
  anbietet; nach Save as kit, wie viele Rollen gespeichert sind.
- **Spalte Role** zwischen Track und Sound: gesetzt als Text, geraten kursiv in
  Klammern („(kick)"), keine als „—"; fehlt die Rolle im Kit, durchgestrichen
  mit Tooltip (K2 a). Ein Klick öffnet die Rollen — je Art eine Nummer mehr als
  vergeben (tom und perc immer), darunter **No role**.
- **Add track:** hat das Kit Rollen ohne Spur, ein Menü „Clap — from 808" …,
  darunter **Empty track**; sonst wie bisher.
- Jede Änderung läuft als ein Schritt über Undo („Kit: 808", „Change role",
  „Add track", „Save as kit"). Von Claude gesetzt: die Wortlaute, die Breite
  der Spalte (64), dass ein erneuter Klick auf dasselbe Kit nur die Zeile neu
  setzt, wenn sich nichts ändert.

### Das Fenster Kits (Skizze gebilligt, Patrik S123, K8 a)

Mit dem Zeichenwerkzeug gezeigt; hier als Beschreibung:

- **Kopf:** „Kits", rechts Undo und Redo.
- **Links die Liste:** Abschnitt *Built-in kits* (die vierzehn), Abschnitt *My
  kits*; darunter **Duplicate**, **Rename**, **Delete**. Ein mitgeliefertes
  Kit trägt ein Schloss.
- **Rechts das gewählte Kit:** Titel; bei einem mitgelieferten der Satz
  „Built-in, read-only — Duplicate makes your own copy". Eine Tabelle, je
  Zeile **Role**, **Sound** (dieselbe Auswahl wie im Drum-Editor, mit Samples,
  Instrument..., Sample file...), **Volume**, **Pan**, ▶ zum Anhören.
  Darunter **Add role ▾** (die Rollen aus K5 a, nummeriert selbst weiter),
  **Remove role**, rechts **Play all** (die Rollen nacheinander).
- **Fuß:** „Used by: …" — die Loops, deren Muster dieses Kit tragen (Feld
  `kit`, K4 a), soweit LumiViz sie kennt (die mitgelieferten und die zuletzt
  geöffneten; die Zeile sagt das); **Close**, **Save**.
- **Anmerkung Patrik zur Skizze:** die Texte in der Auswahl Sound waren nicht
  ganz zu sehen. Gebaut wird: die Spalte Sound nimmt den freien Platz, die
  aufgeklappte Liste ist so breit wie ihr längster Eintrag, ein gekürzter
  Name im geschlossenen Feld endet mit „…" und steht ganz im Tooltip.

### Wie 21c gebaut ist (S124)

- **`loop/KitWindow`** nach der Skizze; geöffnet mit **Edit kits...** im
  Menü des Knopfs Kit (`DrumEditor::openKits`), auf dem Kit des Musters,
  sonst auf dem ersten der Liste. Die Liste: *Built-in kits* mit Schloss
  (selbst gezeichnet, in der Farbe des grauen Texts), *My kits*.
- **Mitgeliefert:** alles grau außer ▶, Play all und Duplicate; der Satz
  „Built-in, read-only — Duplicate makes your own copy".
- **Duplicate** schreibt sofort ein eigenes Kit „<Titel> copy" („copy 2", …)
  aus dem Stand, wie er dasteht, und öffnet es. **Rename** ändert nur den
  Titel und schreibt ihn gleich; Datei und Nennung (`user:<name>`) bleiben,
  Loops finden das Kit weiter. **Delete** fragt nach und löscht die Datei —
  ohne Undo; ein Loop, der das Kit nennt, zeigt danach „(not found)".
- **Undo/Redo** (Kopf, Ctrl+Z, Ctrl+Y, auch im Fenster Instruments, das
  Instrument... von hier öffnet) gelten den Änderungen am offenen Kit:
  Sound, Volume, Pan, Add role, Remove role. Ein anderes Kit wählen leert sie;
  nach Save bleiben sie. Wählen oder Schließen mit ungesicherten Änderungen
  fragt Save, Discard, Cancel.
- **Die Auswahl Sound** ist ein Bauteil (`loop/SoundSelection`), das der
  Drum-Editor mit benutzt: Kit, Samples, My samples, File, Instrument...,
  Sample file...; im Fenster Kits ohne Record sample... (die Skizze nennt
  es nicht). Ein zu langer Name endet mit „…" und steht ganz im Tooltip; die
  Liste ist so breit wie ihr längster Eintrag — jetzt auch im Drum-Editor.
- **Add role ▾** (Knopf mit Menü wie der Knopf Kit) bietet je Art die Nummer
  hinter der höchsten vergebenen an („kick 2", „tom 3", „ride"); die neue
  Rolle kommt ohne Klang an ihren Platz in der Reihenfolge der Arten.
- **▶ und Play all** bitten das Loop-Panel (`LoopPanel::playStrikes`): je
  Rolle ein Schlag mit ihrem Volume und Pan, einer je Schlag des offenen
  Loops; eine Rolle ohne Klang spielt nicht mit. `playTrack` läuft seither
  über dieselbe Funktion.
- **Used by** zählt die mitgelieferten Loops, die zehn zuletzt geöffneten
  (neu: `rememberOpenedLoop`, das Panel merkt beim Laden und Speichern) und
  den offenen („the open loop"); gerechnet beim Öffnen eines Kits.
- Nach Save, Rename, Duplicate und Delete zeigt der Drum-Editor Knopf Kit und
  Etiketten neu — „(changed)" misst gegen das Kit, wie es jetzt in der Datei
  steht.
- Von Claude gesetzt (nicht vorgelegt): die Wortlaute; der Titel einer Kopie;
  Rename nur als Titel; Delete ohne Undo; Undo nur für das offene Kit; ein
  Schlag je Schlag des Loops bei Play all; zehn zuletzt geöffnete Loops; die
  Beschreibung des Kits nur als Tooltip am Titel; das Fenster Instruments des
  Fensters Kits ist ein eigenes (nicht das des Drum-Editors).
- Gesehen am Bild aus dem Test: in der gewählten Zeile scheinen an den
  Rändern der Zellen schmale Striche der Auswahlfarbe durch — kosmetisch,
  offen.

### Wie K10 a und K11 a gebaut sind (S124)

- **Modell** (`loop/DrumKit`): `KitOptions`, `applyKit(Loop&, muster, kit,
  optionen)` — erst der Wechsel wie bisher, dann leere fremde Spuren weg, dann
  je fehlende Rolle eine Spur vor der ersten, deren Rolle im Kit später kommt
  (Spuren, die das Kit nicht kennt, bleiben dahinter); `trackFromKitSound`,
  `freeTrackName` (auch Add track nimmt sie jetzt). `KitChange` nennt
  `created` und `entfernt`.
- **Drum-Editor:** die Haken unter den Kits im Menü (`kitOptions`,
  `setKitOptions`, Einstellungen `loop/kitAddAllRoles`,
  `loop/kitRemoveEmpty`); die Zeile unter dem Kopf nennt „n tracks created"
  und „empty, not in the kit, removed: …"; das * im Etikett und die Zeile
  `drumNotInKit` (K11 a).

### Die Entscheide zu 21d (Patrik S124)

| Entscheid | Inhalt |
|---|---|
| **D1 a** | Aus den ZIPs von DrumGizmo (DRSKit 2,80 GB, CrocellKit 5,65 GB) nur holen, was gebraucht wird: erst das Inhaltsverzeichnis über Teil-Abrufe, dann die Auswahl mit Größe zur Freigabe. Verworfen: beide ganz laden (b, 8,45 GB bei 56 GB frei), DRSKit ganz und vom CrocellKit der Stereo MIX (c — dort fehlen Urheber und Lizenz). |
| **D1b** | Die Auswahl: 37 Anschläge, 296,5 MB, je Instrument der Anschlag, dessen `power` 25 % (leise), 60 % (mittel) oder 90 % (voll) der Spanne am nächsten liegt (die Anteile von Claude gesetzt). |
| **D2 a** | Stereo, 16 Bit, 44100 Hz. Verworfen: Mono wie die übrigen Samples (b). |
| **D3 a** | ~~Schluss bei −50 dB unter der Spitze, die letzten 10 % ausgeblendet~~ — ersetzt durch D5 a. |
| **D4 a** | crash 2 in Hardrock: der Schlag mit dem Schaft (`Crash_right_shank`, 13,98 MB mehr), weil der Tip-Anschlag auch bei Volume 1 6,6 dB unter crash 1 blieb. Verworfen: Ausnahme im Test (b), nur ein Crash (c). |
| **D5 a** | ~~(ersetzt durch D6 a)~~ Befund Patrik: die Hats klangen einzeln abgeschnitten. Gemessen: gegen die Spitze eines scharfen Anschlags liegt −50 dB noch im Körper, 10 % Ausblendung sind bei 0,35 s nur 35 ms. Jetzt: Schluss, wo der Effektivwert (10 ms) 60 dB unter sein Maximum fällt, spätestens am Ende der Datei; ausgeblendet über 30 % der Länge, 50 ms bis 1 s. 27,4 MB statt 21,7. Verworfen: nur für Hats (b), D3 a lassen (c). |
| **D6 a** | Nach D5 a „kaum geändert" (Patrik). Befund dazu: Claudes Hörproben der Reihen hatten jeden Anschlag nach 3 s gekappt — ein Fehler der Probe, nicht der Samples. Jetzt: die Samples behalten ihre ganze Länge; nur die Stille bis 2 ms vor dem Anschlag fällt weg, am Dateiende 10 ms ausgeblendet. Die Aufnahmen klingen selbst in Stille aus, die längste hat 23,8 s (Grenze 30 s); das Kürzen sparte nur noch 3 MB. Verworfen: D5 a lassen (b). |

### Wie 21d gebaut ist (S124)

- **`asset/loop/samples/make_drumgizmo.py`:** `directory` (zentrales
  Verzeichnis der ZIP, auch ZIP64, über HTTP Range; dazu die XMLs),
  `fetch_job` (je Datei der lokale Kopf, dann die Bytes, gegen die Prüfsumme der
  ZIP geprüft), `write` (mischen, auf 44100 Hz, Stille vorn weg, Spitze 0,89,
  `CREDITS.md` ab einer Marke — `make_samples.py` lässt diesen Teil stehen).
- **Die Mischung** (von Claude gesetzt, an den Hörproben zu beurteilen): die
  Nahmikrofone der angeschlagenen Trommel 0 dB in der Mitte, Overheads −6 dB
  links und rechts (CrocellKit: ein mittlerer in der Mitte), Raum −12 dB; die
  Nahmikrofone fremder Trommeln fallen weg. Ein zweites Nahmikrofon wird
  gedreht, wenn es in den ersten 30 ms gegen das erste läuft — so bei beiden
  unteren Snare-Mikrofonen.
- **Die Besen** (`make_drums.py`, Fassung 6): Tap (Rauschen über 1,6 kHz,
  Bandpass um 2,9 kHz, ein Hauch Fell; nach der ersten Messung 7,5 dB zu
  leise, verbreitert), Slap (heller, mehr Fell, ein Klick), Sweep (Rauschen mit
  Anstieg 180 ms, im Kit 500 ms gehalten).
- **Die Kits** (`make_kits.py`): Rock'n'Roll, Hardrock, Heavy Metal, Jazz
  Brushes nach der Tabelle oben; Jazz Brushes trägt den Akzent als `snare 2`.
  Volume nach Messung; je Rolle liegen alle vierzehn Kits innerhalb von 5 dB
  (crash: Rock'n'Roll 4,3 dB unter Hardrock). Stereo-Samples: Hats und Becken
  auf Pan 0.
- **Brush Swing** (`make_showcase.py`): Jazz, 132 BPM, zwölf Schritte je Takt,
  das Muster nennt `jazz_brushes` und trägt die Rollen.
- Nicht gehört von Claude; Hörproben in `.claude/handover/hoerproben_21d/`
  (lokal).

## 4m. Kurze Muster, Auffüllen, Kopie mit Zeitraum, Springen (S124 — Entscheide B1 a bis B4 b)

Anlass: Wunsch Patrik S123 („Bar 1 komponieren und erst nachher die anderen
Bars auffüllen"), Befund Patrik S124 (Kopieren und Einfügen hat einen falschen
Versatz, wenn die Ränder der Auswahl leer sind), Wunsch Patrik S124 (ein Klick
in den Zeitstrahl springt — im Composer ging das schon).

| Entscheid | Inhalt |
|---|---|
| **B1 a** | Ein Muster ist mindestens **1 Takt** lang (`kBarsMin` = 1); neue Muster und Clips beginnen weiter mit **4** (`kBarsNew`). Verworfen: neue mit 1 (b), Untergrenze 2 (c). |
| **B2 a** | Neben **Bars** der Haken **Repeat when lengthening** (gemerkt, zuerst an, derselbe in beiden Editoren): länger gestellt, wiederholen die neuen Takte die bisherigen der Reihe nach; Noten, die über das Ende reichten, werden gekürzt; ein Schritt für Undo. Verworfen: ein eigener Befehl (b), nur Stille (c). |
| **B3 a** | Eine Kopie trägt den **markierten Zeitraum**: im Instrument-Editor merkt sich der Rahmen seine Kanten (auf Schritte gerundet), Ctrl+A das ganze Muster; die Marke rückt um die Breite des Rahmens weiter. Ohne Rahmen (Ctrl+Klick) wie bisher. Der Drum-Editor bleibt (ein Rahmen nimmt dort die leeren Schritte schon mit — mit einem Test belegt). Verworfen: auf ganze Takte runden (b), Einrasten der Marke (c). |
| **B4 b** | **Panel:** Klick oder Ziehen im Lineal springt, wenn der Loop spielt; sonst setzt es die grüne Startmarke, an der Play beginnt (wie der Composer). **Editoren:** zwei Marken — ein Klick in die Taktzeile setzt die **Abspielstelle** (grüne Flagge, dort beginnt Play pattern; spielt das Muster allein, springt es), **Shift**+Klick die **Einfügemarke**. Spielt der ganze Loop, springt ein Klick im Editor nicht. Verworfen: eine Marke für beides (a), nur das Panel (c). |

**E1 a (S124, Wunsch Patrik: Effekte beim Abspielen im Editor an und aus):**
Jeder Clip hat einen Schalter für seine ganze Reihe (`LoopClip::effectsOn`, in
der Datei `fxOn`, nur wenn aus; **`.lvloop` Fassung 7** — ein älteres Programm
spielte einen abgeschalteten Clip mit Effekten). Aus = trocken, die Reihe
bleibt, die Marke **fx** steht matt mit gepunktetem Rand. **Play pattern**
spielt mit den Effekten des **Bezugsclips** (`referenceClip`, `soloVersion` in
`loop/Editing`): der im Loop markierte, wenn er die Basis spielt, sonst der
erste — bis S124 spielte es trocken. Der Knopf **FX** in beiden Editoren
schaltet den Bezugsclip (grau ohne Effekte; der Tooltip nennt den Clip), der
Haken **Effects on** im Fenster Clip effects die markierten Clips (halb bei
verschiedenen). Verworfen: der Schalter für alle Clips der Basis (b), ein
Bypass für den ganzen Loop (c). Von Claude gesetzt: der Schalter als eigenes
Feld am Clip (nicht in der Reihe — sonst zählten zwei Clips mit gleicher
Reihe als verschieden), die Form der matten Marke, die Wortlaute. Tests:
`test_LoopEffectsSwitch.cpp`, zwei Fälle (`LUMIVIZ_FX_SWITCH_IMAGE`).

**Wie es gebaut ist (S124):**
- `kBarsMin` = 1, `kBarsNew` = 4 (`loop/Loop.hpp`); neue Muster und Clips,
  das Lesen ohne `bars` und die Lücke für New clip nehmen `kBarsNew`.
  **`.lvloop` Fassung 6** (von Claude gesetzt): ein älteres Programm streckte
  ein Muster unter 4 Takten auf 4; es liest die Datei weiter und meldet „File
  was written by a newer version".
- `setPatternBars(…, repeat)` und `repeatWhenLengthening`
  (`loop/Editing`, Einstellung `loop/repeatWhenLengthening`).
- `copyNotes(…, timeSpan)` (`loop/Auswahl`); `NoteGrid::timeSpan` —
  er gilt, solange genau die Noten markiert sind, die der Rahmen markiert hat;
  Ctrl+Rahmen erweitert ihn; Ctrl+D dupliziert hinter den Rahmen.
- `LoopPlayer::jumpTo` setzt die Stelle im Klangerzeuger (Echo und Hall
  vergessen, `kJumpMs`); `BarRuler::positionSelected`, `setStartMarker`,
  `stepAtX`; `LoopPanel::setStartPosition` (ein neu geladener Loop beginnt
  vorn); `StepGrid`/`NoteGrid::setPlayhead`, das Signal
  `playheadSelected` bis ins Panel. Derselbe Schritt noch einmal geklickt
  springt erneut. Die Hinweiszeilen beider Editoren nennen beide Klicks.
- Von Claude gesetzt: die Farbe der Abspielstelle (Grün 80/200/120), die Form
  (Flagge im Editor, Dreieck im Lineal), dass die Startmarke im Lineal nur zu
  sehen ist, solange der Loop nicht spielt.
- Tests: `test_LoopBarsJump.cpp` (vier Fälle); in den Tests der Editoren
  setzt jetzt Shift+Klick die Einfügemarke; die Fassung 6 in fünf Tests.

### Die Marke läuft mit — Arrangement, Editoren, Composer (S127)

**Wunsch Patrik S127:** spielt im Composer der Loop, der im Loop-Editor offen
ist, läuft die Zeit dort simultan mit. **Entscheide:** W1 a — Panel Loop
(Marke im Arrangement), Drum- und Instrument-Editor (Marke im Muster, solange
die Stelle in einem Clip dieses Musters liegt); Zusatz Patrik: dieselbe
Kaskade auch vom Panel Loop zu den Editoren, beim Play des ganzen Loops. W2 a
— spielt der Composer denselben Loop mehrfach zugleich, zählt der gerade
lauteste Clip (Pegelkurve, ohne Gain — die Regel des laufenden Songs). W3 a —
Haken **Scroll with playhead** im Panel Loop (`loop/scrollWithPlayhead`,
Vorgabe an), gilt für Panel und Editoren bei jeder Wiedergabe; die Art aus der
Einstellung des Composers. Vorher rollte die Achse beim eigenen Play fest
seitenweise, die Editoren gar nicht.

**Gebaut (S127):**
- `Loop::positionInPattern(schritt, muster)` (Clips eingeschalteter Kanäle
  zuerst, Wiederholungen eingerechnet), `Loop::stepsFromMs`.
- `AudioRouting::loopPositionMs(datei)` — je Takt die Stelle im Durchlauf des
  lautesten Clips je Loop-Datei (nach der Uhr, nicht nach dem Klangerzeuger);
  `Session::loopPositionMs`, nach außen `composer::loopPositionMs` und
  `composer::followPlayheadPageWise` (`AppConnection`).
- `LoopPanel::showStatus`: die Stelle im Arrangement aus dem eigenen Play oder
  — spielt das Panel nicht — aus dem Composer; daraus Achse, *Bar · Step* und
  je Editor `showMarker` (die Marke ohne den Knopf Play pattern).
- `lumi::ui::Axis::scrollForMarker` (die Regel des Mitlaufens als Funktion),
  genutzt von der Achse und von `DrumEditor`/`InstrumentEditor::showMarker`;
  nicht, solange am Rollbalken gezogen wird.
- Tests: `test_LoopFollowPlayhead` (Umrechnung, Regel des Mitrollens), in
  `test_LoopPlayer` „S127 W2“ (Stelle je Loop, lautester Clip, Gain zählt
  nicht) und „S127 W1 W3“ (Kaskade beim Play, Haken). **Nicht im Test:** der
  Weg Composer → Panel als Ganzes (braucht eine Sitzung mit Fenster) — die
  Teile davor und danach sind je für sich geprüft.
- Von Claude gesetzt: die Marke des Composers ist dieselbe rote; die Stelle
  folgt der Uhr des Composers, auch angehalten.

**Sichttest 11, W8 (S130):** spielten zwei Clips desselben Loops zugleich,
zeigte das Panel nur die Stelle des lauteren. **Entscheid Patrik W8 a:**
jede Stelle, an der der Composer den Loop gerade spielt, bekommt eine Marke —
im Arrangement und in den Editoren (dort, soweit sie in einem Clip des
offenen Musters liegt). Der lauteste Clip (Regel W2 a) hat die volle Marke,
die anderen sind blasser, wie die zweite Marke des Composers im Fenster der
Überlappung (dieselbe Farbe, Deckkraft 120). *Bar · Step* und *Scroll with
playhead* folgen weiter dem lautesten. Verworfen: b (höchstens zwei Marken),
c (bei W2 a bleiben).
- `AudioRouting::loopPositionsMs(datei)` — alle Stellen, der lauteste zuerst,
  dann nach Pegel; `loopPositionMs` ist deren erste. Die Abfrage
  `loop/ComposerQueries::loopPositionsMs` liefert die Liste
  (`composerLoopPositionsMs`, `composerLoopPositionMs` = die erste).
- `BarRuler::setSecondaryPositionSteps`, `DrumEditor`/`InstrumentEditor::
  showMarker(schritt, art, neben)`; beim eigenen Play keine blassen Marken.
- Tests: in „S127 W2“ die Liste, neu „S130 W8 a“ (`test_LoopPlayer`, drei
  Stellen, Achse und Editor); `LUMIVIZ_LOOP_W8_IMAGE=<datei.png>` legt Bilder
  von Achse und Editor ab.

**Der zweite Fall von W8 (S130, Befund Patrik am Bild):** gemeint war auch —
und im Bild des Sichttests zu sehen — dasselbe Muster **im Loop selbst**
zweimal zur selben Zeit (Grund in *Drums* ab Takt 1 und in *Percussion* ab
Takt 2). `Loop::positionInPattern` gab nur die Stelle des ersten Clips (oberster
eingeschalteter Kanal, von Claude in S127 gesetzt). **Entscheid Patrik
W8-2 a:** jeder Clip des offenen Musters, der an der Stelle in einem
eingeschalteten Kanal liegt, bekommt im Editor eine Marke; voll die des
**zuletzt begonnenen**, die früher begonnenen blasser (bei gleichem Anfang
der obere Kanal zuerst). Ein ausgeschalteter Kanal nur, wenn kein
eingeschalteter dort liegt, und dann eine Marke. Verworfen: b (voll der
oberste Kanal). Beide Fälle wirken zusammen: voll ist nur die eine Marke des
lautesten Composer-Clips in seinem zuletzt begonnenen Clip, alles andere ist
blasser. Gilt auch beim eigenen Play des ganzen Loops.
- `Loop::positionsInPattern(schritt, muster)`; `positionInPattern` ist deren erste.
- Tests: in „S127 W1 Loop“ (`test_LoopFollowPlayhead`) die Reihenfolge, neu
  „S130 W8-2 a“ (`test_LoopPlayer`, Play des ganzen Loops).

### Loop-Kleinkram (Plan S125, fortgesetzt S127)

- ✅ **3b** (S127): eine `.lvloop` ins echte Composer-Panel gezogen — in
  `test_ComposerPanel` „S127 Loop 3b Panel“: ein Ton-Clip so lang wie ein
  Durchlauf, ohne Quelllänge, auf dem Raster, Undo „Add song“ (wie ein Song);
  ein zweiter Loop dahinter, das Ende folgt ihm; in einem Bild-Kanal entsteht
  kein Bild-Clip. Ein Loop mit Effekten im Composer — in `test_LoopPlayer`
  „S127 Loop 3b im Composer“: das Programm des Klangerzeugers trägt die
  Effekte (`effects`, `buses`), an der Stelle eines Clips mit Effekten kommt
  Ton, nichts ist NaN.
- ✅ **4** (S127): Effektlast mit vielen Clips — `test_LoopEffects` „viele
  Clips mit Effekten“: je Kanal ein Clip mit Verzerrer, Echo und Hall, auf
  jedem Schlag ein Schlag. **Gemessen unter Release-clang** (schlechtester von
  drei Läufen, Taktprobe ruhig): 1 Clip 1,4 ms, 8 Clips 11,3 ms, 16 Clips
  23,4 ms, 32 Clips 52,7 ms je Sekunde Ton — linear, rund 1,5 ms je Clip;
  32 Clips sind gut 5 % eines Kerns. Der Ton-Thread trägt das weit. Unter
  Testing-MSVC 9 s Laufzeit, Zahlen dort ohne Aussage.
- ✅ **6** (S127): `mixerRemoveSource` in der Doku von BASS — sie sagt kein
  Warten auf einen laufenden `STREAMPROC` zu; LumiViz verlässt sich nicht
  darauf (Klangerzeuger leben länger als ihre Quelle). Beleg in §4 unter
  „Nicht geprüft“.
- ✅ **5** (S127): Debug-MSVC baut alle Ziele ohne Fehler (LumiViz, Tests,
  Standalones); der volle Lauf unter Release-clang 1271 / 1271, 0 Skips.
- **7a — entschieden (Patrik S127, a):** beim **Play** des ganzen Loops meldet
  das Panel Loop ihn als laufenden Song, wie der Composer einen Loop-Clip
  (Tags, ohne Titel der Dateiname; Länge ein Durchlauf, Stelle im Durchlauf);
  das Panel Player zeigt „Loop - <Titel>“; bei **Stop** meldet wieder der
  Player seinen Song. **Play pattern** meldet nichts (Vorhören). Verworfen:
  auch Play pattern melden, alles lassen. ✅ **Gebaut (S127):**
  `loop::loopAsSong` (in `loop/Offen`, auch von der Tonführung benutzt),
  `reportRunningLoop`/`runningLoop`; `LoopPanel::reportSong` im Takt —
  Songwechsel bei neuen Tags, Datei oder Länge, „läuft“, die Stelle zehnmal je
  Sekunde und nach einem Sprung, an den Renderer in jedem Takt; endet es, der
  Song des Players (oder nichts, wenn der Composer den Ton übernommen hat — er
  meldet seinen selbst). Das Player-Panel zeigt „Loop - <Titel>“, auch wenn es
  erst danach sichtbar wird. **Von mir gesetzt:** ein noch nie gespeicherter
  Loop meldet sich nicht (ein Song ohne Datei heißt für Player-Panel und Tag
  View „kein Titel“). Test: in `test_LoopPlayer` „S127 7a“.
- **7b — entschieden (Patrik S127, a), mit Skizze:** Kanäle im Panel Loop und
  Spuren im Drum-Editor umsortieren wie die Kanäle im Composer (S100). **Die
  Skizze als Beschreibung:** links die Namensspalte der Achse; ein Kanal wird
  an seinem Namen gegriffen und nach oben oder unten gezogen, der gegriffene
  Name steht gestrichelt mit einem Griff-Symbol, seine Clips blass, und ein
  blauer Strich über die ganze Breite zeigt, wo er landet; Esc bricht ab. Im
  Rechtsklick auf die Zeile **Move channel up** / **Move channel down**
  (zwischen *Rename channel...* und *Turn channel off*). Im Drum-Editor
  dasselbe an der Spalte der Spurnamen: Ziehen mit Strich zwischen den
  Spuren, im Rechtsklick **Move track up** / **Move track down** (zwischen
  *Rename track...* und *Remove track*). Clips, Schritte, Lautstärken, Klang
  und Auswahl gehen mit; jede Verschiebung ein Undo-Schritt; der Klang ändert
  sich nicht (die Reihenfolge steht in der `.lvloop`, keine neue Fassung). Der
  Instrument-Editor hat keine Spuren. Verworfen: nur Rechtsklick, nur Kanäle.
  ✅ **Gebaut (S127):** `shiftChannel`, `moveTrack` (mit der Zeile
  der Schritte), `slotAfterMove` in `loop/Editing`;
  `BarRuler::shiftChannel` — Ziehen am Namen mit offener und geschlossener
  Hand, die Zeile hervorgehoben, ein Strich in der Farbe der Auswahl, Esc
  bricht ab; Marken und Auswahl folgen ihrem Kanal; Undo „Move channel“.
  `DrumEditor::moveTrack` — Ziehen am Spurnamen (Zeiger Hand, Tooltip
  „Drag to move the track“), die Zeile hervorgehoben, ein Strich zwischen den
  Spuren, Esc bricht ab; die gewählte Spur und die Spur, für die das Fenster
  Instruments, der Creator, „Edit sound…“ oder das Feld „…“ offen ist, folgen
  ihr; Undo „Move track“. **Abweichung von der Skizze, von mir gesetzt:** statt
  des gestrichelten Namens und blasser Clips ist die gezogene Zeile
  hervorgehoben — so wie im Composer. Tests in `test_LoopMenus` „S127 7b“
  (Modell, Taktachse, Drum-Editor; `LUMIVIZ_LOOP_REORDER_IMAGE` legt je ein
  Bild während des Ziehens ab). (In der Vorlage hatte ich gesagt, die Geste zum
  Ziehen gebe es in der Basis `Axis` schon — falsch, sie steckt in der
  Zeitachse des Composers; für die Taktachse wird sie nach diesem Vorbild
  gebaut.)
- **7c Cowbell/Clave als Samples — C1 entschieden (Patrik S128, a):** die
  Cowbell aus TamTam Drum Kits (OLPC, CC BY 3.0: `cowbell.wav`,
  `cowbell_tip.wav`, einzeln aus dem ZIP), die Clave als ein Schlag aus
  *Clave son 2-3* der ESMUC auf Wikimedia Commons (CC0, 34 MB, Original
  außerhalb des Repos). In OLPC gibt es keine Clave: gesucht in den
  ZIP-Verzeichnissen aller 78 Einträge des Hochladers `sj@laptop.org`
  (nur Clavichord, Woodblock). Verworfen: b (`Claves.ogg`, gemeinfrei, aber
  Ogg und ohne nachvollziehbaren Urheber), c (Clave bleibt gerechnet).
  ✅ **Gebaut (S128):** `lib:cowbell`, `lib:cowbell_tip`, `lib:clave` —
  `make_samples.py` schneidet den Schlag (Fenster 1,95–2,20 s, 400 ms, dann
  wie die anderen); die 38 alten kommen byte-gleich heraus. Gemessen: die
  Cowbells 274 und 246 ms, die Clave 244 ms, bei −40 dB nach 89 ms; der
  Rauschboden der Aufnahme liegt um −101 dBFS. `CREDITS.md` mit eigenem
  Abschnitt, `THIRD_PARTY_NOTICES.md`, Handbuch 1.177.0, Test
  `test_LoopSample` (78 Samples). **Nicht gehört.**
- **7c C2 — entschieden (Patrik S128, a), Grundton C2-G a:** die
  Instrumente `cowbell` und `clave` spielen die Aufnahmen (je eine
  Sample-Schicht, `make_sample_instruments.py`; die gerechneten aus
  `make_genres.py` entfallen), Name, Art und Genres bleiben. Der Grundton
  liegt auf der Note der Loops, nicht auf der gemessenen Tonhöhe (die
  Cowbell misst YIN B3, die stärksten Linien 458 und 501 Hz): Cowbell 81
  (Afrobeat 81/84, Reggaeton 79/84 — Verschiebung −2 bis +3 Halbtöne),
  Clave 84 (Bossa). Verworfen: b (die gerechneten bleiben als `*_synth`),
  c (nur die Kits); beim Grundton b (84). Kits: Reggaeton perc 3
  `lib:cowbell`, Hand drums perc 4 `lib:clave`. ✅ **Gebaut (S128):**
  Hülle Sustain 1, Release 400 ms (die Hülle kürzt den Schlag nicht);
  Level gegen die gerechneten gemessen — nur ihr Kanal aus den drei Loops
  gerechnet, die Summe der Beträge vorher/nachher auf 0,1 dB gleich
  (Cowbell 0,64, Clave 0,49). Kit-Volume aus dem gemessenen Pegel
  (`lib:cowbell` −19,2 dB, `lib:clave` −19,5 dB bei Volume 1, Release-clang).
  `loop_werte.txt` neu (die zwei Instrumente; Afrobeat, Reggaeton, Bossa
  in der Summe unter 0,03 % anders). **Von mir gesetzt:** in
  `test_LoopInstrument` sind Cowbell und Clave von der Prüfung „klingt auf
  der gespielten Note“ ausgenommen wie die Drums — Folge von C2-G a.
  Hörproben unter `.claude/handover/hoerproben_s128/` (vorher, nachher,
  die Cowbell bei zwei Grundtönen). **Nicht gehört.**
- **7d Namensraum Composer ↔ loop — entschieden (Patrik S128, N1 b):** die
  Abhängigkeit läuft in einer Richtung, der Composer kennt den Loop, der
  Loop den Composer nicht. Die drei Fragen des Panels Loop (führt der
  Composer den Ton, an welcher Stelle spielt er diesen Loop, rollt die Marke
  seitenweise) gehen über die Schnittstelle `loop/ComposerQueries`; der
  Composer meldet seine Antworten mit `composer::registerLoopQueries` an, das
  Hauptfenster ruft es vor `setupUi()`. Ohne Anmeldung (ein Test ohne
  Composer): führt nicht, −1, stetig. Die Farbreihen liegen in
  `UI/widgets/ColorSeries` (`ColorSeries::Cool`/`Warm`), neben der
  gemeinsamen `Axis`; `composer::seriesColor` ruft sie. Verworfen: a (nur
  die Farben verlegen, die Fragen über `composer/AppConnection` lassen) — die
  hatte ich zuerst empfohlen; Patrik: b ist sauberer, und b schloss a ein.
  ✅ **Gebaut (S128):** Tests in `test_LoopComposerQueries` — Vorgaben und
  Weitergabe, die Anmeldung des Composers, die Farbreihen, und ein Fall,
  der die Richtung festhält: keine Datei unter `include/loop`, `src/loop`
  bindet etwas aus `composer/` ein.
- **7e Tests ohne Arbeitsdateien — entschieden (Patrik S129, W1 a, W2 a):**
  die Tests, die „jeden mitgelieferten Loop“ prüfen, nehmen nur, was
  `asset/Asset.cmake` im Block `lumi_asset(loop …)` nennt (`genres/*.lvloop`,
  `*_demo.lvloop`) — dieselbe Liste, nach der der Bau neben die Exe kopiert.
  Anlass: `LUMIVIZ_LOOP_VALUES_WRITE=1` nahm Patriks Arbeitsdatei
  `mytest.lvloop` auf, und sieben weitere standen schon in `loop_werte.txt`;
  eine geänderte oder halb fertige Arbeitsdatei ließ Tests fehlschlagen.
  W1 a: die Muster werden aus `Asset.cmake` gelesen
  (`looptest::bundledLoops()` in `LoopWithoutEngine.hpp`), nicht im Test
  nachgeschrieben (verworfen b) und nicht durch Verlegen der Arbeitsdateien
  ersetzt (verworfen c). W2 a: alle drei Schleifen — `test_LoopValues`,
  `test_LoopEffectBlocks`, `test_ComposerLoudness` (Beleg L3b). ✅ **Gebaut
  (S129):** 38 Loops je Fall; aus `loop_werte.txt` fielen die sieben Zeilen
  der Arbeitsdateien weg, sonst unverändert.

### Zoom in den Editoren (S135 — Entscheid Patrik E-Z1 a; gebaut)

✅ **E-Z1 a** (Patrik S135, auf seinen Wunsch „zoomen des Editors“): **In beiden
Editoren dieselben Gesten wie in der Zeitachse** (S102): Ctrl+Rad zoomt die
Zeit, Alt+Rad die Höhe (im Instrument-Editor die Zeilen der Tonhöhen, im
Drum-Editor die Spuren), Ctrl+Alt+Rad beides, um die Stelle unter der Maus.
Im Kopf ein Knopf *Fit*: das ganze Muster in der Breite, die Noten in der Höhe.
Das Rad allein und Shift+Rad rollen wie bisher. Verworfen: b (nur der
Instrument-Editor — ein Kurzbefehl, der in einem Fenster des Loops geht und im
anderen nicht), c (Regler im Kopf statt Gesten — die Gesten der Zeitachse
gelten schon, *Fit* und die Hinweiszeile machen sie sichtbar).

- **Gebaut (S135):** `NoteGrid` und `StepGrid` tragen die Breite eines
  Schritts (4 … 96 px, Faktor `Axis::kZoomStep` 1,25 je Raste) und die Höhe
  der Zeilen in Prozent (Schritt `Axis::kHeightStep`, bis `Axis::kPitchMax`);
  die festen `kStepWidth`/`kRowHeight` sind die Normalgröße. Der Kniff
  gegen das Alt-Menü unter Windows steht jetzt einmal in
  `Axis::detachAltFromMenu`, Achse und beide Editoren rufen ihn. *Fit*
  (`instrumentFit`, `drumFit`) mit den Gesten im Tooltip; die Hinweiszeile ohne
  Auswahl nennt „Ctrl+wheel zooms the time, Alt+wheel the height“. Der Versatz
  des Strum (24e I) wächst mit der Breite eines Schritts mit.
- **Von Claude gesetzt, nicht vorgelegt:** im Drum-Editor geht die Höhe nicht
  unter 100 % (`kRowPercentMin`) — links stehen in jeder Spur Bedienelemente
  (Stumm, Name, Rolle, Klang, Vol, Pan), die so hoch sind; *Fit* setzt dort die
  Spuren auf 100 % (sie sind ohne senkrechtes Rollen immer alle zu sehen). Im
  Instrument-Editor rechnet *Fit* die Höhe aus den Noten mit einer Zeile Luft
  oben und unten, auf ganze 10 % abgerundet; ohne Noten 100 % um C4. Der Zoom
  wird nicht gemerkt — jedes neue Fenster beginnt in Normalgröße (Folgefrage).
- **Belegt** in `test_LoopEditorZoom` (drei Fälle: Gesten, Grenzen, Stelle unter
  der Maus, feines Rad, Fit, Kopfzeilen des Drum-Editors); `*Loop*,*Instrument*,
  *Drum*,*Achse*,*Composer Panel*` unter Release-clang (281) und Testing-MSVC
  (279, ohne Loop Werte) grün.

---

## 4n. Lautstärke im Loop (S139 — Entscheide LL1 a bis LL5 a; nicht gebaut)

**Anlass** (Patrik S139): „gewisse Instrumente scheinen in der Gesamtzusammenstellung
eines Loops teilweise etwas leise (Titanium-Beispiel)". **LL1 a:** zuerst messen, dann
entscheiden.

**Befund** (gemessen S139, EBU R128 mit eigenem Messer, Probe EBU Tech 3341 Fall 1:
−23,04 statt −23,0 LUFS; Release-clang, ohne Engine; Dateien und Skripte lokal unter
`.claude/handover/lautheit_s139/`):

- `titanium_versuch.lvloop` je Kanal: Drums −22,8 LUFS, Piano −25,9, Chords −29,0,
  Bass −29,4, Lead −32,7, Pad −36,6, FX −37,1, **Guitar −45,2** (22 LU unter den Drums).
- Alle 107 Instrumente mit derselben Probe (Tonleiter über zwei Oktaven und Akkord,
  Loop 0,6; der Fall „das Beispiel instrument_demo“ mit `LUMIVIZ_INSTRUMENT_WAV`),
  Short-term-Maximum (3 s): ohne Drums **−31,5** (`muted_guitar`) bis **−10,6**
  (`thumb_piano`), **21 LU**; Median −17,9; mittlere 80 % −26,1 bis −13,7. Die gezupften
  Saiten liegen unten (`clean_guitar` −28,6, `nylon_guitar` −27,3), die Fassungen `_old`
  ebenso — nicht erst das Saitenmodell. Das integrierte Maß gibt fast dieselbe Reihe.
- Die Gitarre in Titanium: Instrument −28,6, Loop 0,26 (−7,3 dB gegen die Probe),
  Muster 0,55 (−5,2 dB), leisere Noten. Keine Stelle im Loop hebt über 1 an
  (Note, Drum-Spur, Muster, Loop je 0 … 1; am `LoopClip` und am `Channel` keine Lautstärke).
- **Ursache: vor allem die Instrumente** — gleiche Lautstärke klingt bis 21 LU verschieden.

✅ **LL2 a** (Patrik S139): **Jedes mitgelieferte Instrument auf eine gemeinsame
Bezugslautheit** — Short-term-Maximum der Standardprobe, Bezug der heutige Median, rund
−18 LUFS; ein Test hält jedes auf ±1 LU fest. Das Fenster *Instruments* zeigt beim Speichern
eines eigenen Instruments die Abweichung und bietet *Match level* an. Die mitgelieferten
Loops werden nachgezogen, sodass sie klingen wie bisher (Muster-Lautstärke mal Kehrwert);
danach `loop_werte.txt` neu und den Diff prüfen; käme eine Muster-Lautstärke über 1, braucht
es die Lautstärke über 1 am Clip (LL3). Gemischt wird danach mit den Lautstärken im Loop.
Verworfen: b (*Match loudness* je Loop — jeder Loop gliche die Fehler der Instrumente einzeln
aus), c (nur Lautstärke über 1, von Hand — behebt die Ursache nicht). Kippt, wenn Instrumente
bewusst verschieden laut bleiben sollen (dann ein Bezug je Art).

✅ **LL3 a** (Patrik S139): **Ein Fader je Kanal** im Loop-Panel, in dB von −∞ bis
+24 dB (wie das Gain im Composer), Vorgabe 0 dB, in der `.lvloop` am Kanal. Am Clip kein
eigener Pegel — was ein einzelner Clip anders braucht, setzt der Verlauf Expression aus
[Spielweisen_Konzept.md](Spielweisen_Konzept.md) SF5 d (flach = ein fester Pegel).
Verworfen: b (Gain je Clip wie im Composer — jeder Clip einzeln, ein neuer käme mit 0 dB;
neben dem Verlauf zwei Felder für dieselbe Sache), c (beides — eine dritte Angabe). Kippt,
wenn ein Kanal bewusst verschiedene Instrumente abwechselt.

✅ **LL4 a** (Patrik S139): **Ein Maß für alles, EBU R128.** Drum-Klänge mit dem
Momentary-Maximum (400 ms) eines Schlags, Instrumente mit dem Short-term-Maximum der
Probe. Die **Kick** bekommt die Bezugslautheit der Instrumente; die übrigen Rollen behalten
ihren heutigen Abstand zur Kick (aus `ZIEL_DB` in `make_kits.py`, S123): Snare −2,
Clap −4, Hat −7, Open hat −2, Ride −5, Crash 0, Tom +2, Perc −3, FX 0. `make_kits.py`
rechnet die Volumes neu, die mitgelieferten Loops werden wie bei LL2 a nachgezogen.
Verworfen: b (Kits mit eigenem Maß und Bezug — Drums gegen Instrumente in jedem Loop von
Hand), c (alle Rollen gleich laut — gegen die gewollten Abstände). Kippt, wenn die Kick
nicht der Anker ist (Anker je Kit). Die Abstände sind aus `ZIEL_DB` abgelesen, nicht neu
gemessen — beim Bau prüfen, ob das neue Maß sie bestätigt.

✅ **LL5 a** (Patrik S139): **Stufe 27 jetzt bauen**, danach weiter mit dem
Spielweisen-Konzept — die Spielweisen bauen auf der Lautstärke auf (der Verlauf Expression
aus SF5 d rechnet mit dem Fader; Hörproben neuer Bauarten gegen gleich laute Instrumente).
Verworfen: b (zuerst das Spielweisen-Konzept fertig). Die Stufen:

| Stufe | Inhalt |
|---|---|
| 27a ✅ | Die Messung zieht von `composer/` nach `audio/` (`lumi::audio`; der Wächter S128 verbietet `loop/` → `composer/`); der Composer liest von dort; dazu Momentary- und Short-term-Maximum; die Fälle aus EBU Tech 3341 am neuen Ort |
| 27b ✅ | Messen im Programm: Standardprobe je Instrument, ein Schlag je Drum-Klang; ein Fall meldet alle Werte, ändert nichts |
| 27c ✅ | Die mitgelieferten Instrumente auf den Bezug — vorher Frage an Patrik: neues Feld *Level* am Instrument oder Schicht-Pegel verrechnen; Loops nachziehen, `loop_werte.txt` neu, Diff prüfen; Test hält ±1 LU |
| 27d ✅ | Kits nach LL4 a: `make_kits.py` auf das neue Maß, Kick als Anker, Abstände prüfen, Loops nachziehen |
| 27e | Fader je Kanal nach LL3 a: 27e-1 ✅ Modell, `.lvloop` Fassung 11, Klang (vor 27c, LL8 a); 27e-2 ✅ Oberfläche, zuerst die Skizze; 27e-3 ✅ Begrenzer am Ausgang (LL7 a, LL13 a) |
| 27f ✅ | *Match level* im Fenster *Instruments* und im Creator; zuerst die Skizze |
| 27g ✅ | Abschluss: Handbuch, Sichttest-Liste, Hörprobe Titanium vorher/nachher, voller Lauf — **ohne den vollen Lauf** (Patrik S139: „noch immer nicht“) |

**Wie 27a gebaut ist (S139):** `audio/Lautheit.hpp` (`lumi::audio`) statt `composer/Lautheit.hpp`;
der Composer nennt die Namen mit `audio::`. `Loudness` trägt dazu `momentaryMaxLufs` und
`shortTermMaxLufs` — gleitende Rechteckfenster von 0,4 s und 3 s ohne Gate (EBU Tech 3341, 2023,
S. 7), **je Abtastwert**, nicht in Stücken von 100 ms: Fall 13 verlangt für einen Ton von genau
400 ms, um i · 20 ms versetzt, Max M = −23,0 ± 0,1; die Summe im Fenster wird nach jedem Umlauf
neu gezählt. Kürzer als das Fenster: `kLufsSilence`. Die integrierte Lautheit rechnet Bit für Bit
wie vorher. `test_ComposerLoudness.cpp`: zwei Fälle mehr — 1, 2, 9, 10, 12, 13 aus Tabelle 1 bei
48 und 44,1 kHz (11 und 14 sind für laufende Anzeigen), dazu kurze Töne, Stille, ein Schlag in
langer Stille, stückweises Füttern. Der Wächter S128 bleibt grün.

**Wie 27b gebaut ist (S139):** `loop/Pegel` — `standardProbe(instrument, art)` (120 BPM,
C-Dur über zwei Oktaven je zwei Schritte mit 0,9, zwei Schritte Pause, Akkord 1-3-5-8 einen
Takt mit 0,7, ein Takt Ausklang; Grundton C4, Art `bass` C2; Loop und Muster 1),
`computeStandardProbe` (wie das Programm: `plane` mit den Saiten dieses Instruments, Töne
aus `renderTone`, `compute` — auch für ein Instrument ohne Datei), `measureInstrument`
(Short-term-Maximum), `measureStrike` (Momentary-Maximum, eine Sekunde Stille dahinter),
`measureDrumInstrument` (C2, `kTrackDurationMs`). `test_LoopLevel.cpp`: drei Fälle — Aufbau der
Probe; halbe Lautstärke misst 6,02 dB leiser (`organ`, `clean_guitar`); ein Messfall, der
alle Instrumente und je Kit jede Rolle meldet (`LUMIVIZ_LEVEL_FILE=<datei.tsv>`).

**Gemessen mit 27b** (Release-clang, Werte lokal unter `.claude/handover/lautheit_s139/`):

- 87 Instrumente ohne Drums: **−28,3** (`pizzicato_violin`) bis **−6,1** (`thumb_piano`)
  LUFS S max, **Median −13,4** — deckt sich mit der Messung vor 27b (−17,9 bei Loop 0,6,
  also 4,4 dB tiefer). 69 der 87 tragen heute ein Volume unter 1 (`clean_guitar` 0,398).
- Auf den Median kämen **29 Instrumente nur mit Volume über 1** — bis 5,55
  (`pizzicato_violin`, +14,9 dB), 4,57 (`muted_guitar`), 3,85 (`shape_bolt_pluck`). Volume
  (`level` in der `.lvinst`) ist heute auf 0 … 1 begrenzt → Frage vor 27c.
- **Kits: der Abstand zur Kick nach R128 bestätigt `ZIEL_DB` nicht** (Median über die
  Kits, LUFS M max): Snare +1,0 (Ziel −2), Clap −1,2 (−4), Hat −2,4 (−7), Open hat +4,0
  (−2), Ride −1,6 (−5), Crash +6,4 (0), Tom +3,6 (+2), Perc +0,5 (−3), Rim −2,9, FX +2,6.
  Das K-Filter hebt die Höhen, das Fenster von 0,4 s zählt den Ausklang von Crash und
  Open hat mit; der Effektivwert der ersten 300 ms (S123) tat beides nicht → Frage vor 27d.

✅ **LL6 a** (Patrik S139): **Das Volume des Instruments darf über 1, bis +24 dB (× 15,85)**
— dieselbe Grenze wie der Fader je Kanal (LL3 a) und das Gain im Composer; im Creator in dB
(−∞ … +24, Vorgabe 0 dB), in der Datei `level` linear; `.lvinst` Fassung 13 (eine ältere
schnitte über 1 ab). 27c setzt jedes mitgelieferte Instrument auf `level` mal den Abstand
zum Bezug. Verworfen: c (Bezug auf das leiseste, rund −28 LUFS — alles bis 22 dB leiser, der
Loop kann nicht anheben). Vor dem Schreiben die Spitzen prüfen (Bedingung aus der Vorlage).

**Spitzen nach dem Angleich** (S139, aus Spitze und Short-term-Maximum der Probe): der
Scheitelfaktor reicht bis 22,9 dB (`muted_guitar`), 21,8 (`pizzicato_violin`), 19,8
(`clave`); auf dem Bezug bei Loop 1 läge `muted_guitar` bei +9,5 dBFS, bei Loop 0,5 kämen
8 Proben über 0 dBFS. Ein tieferer Bezug löst es kaum (keine Probe über 0 dBFS bei Loop 1
erst bei rund −23 LUFS) — Übersteuern entsteht in der Summe am Ausgang.

✅ **LL7 a** (Patrik S139): **Der Bezug bleibt der Median, −13,4 LUFS S max bei Loop 1**
(dasselbe, was LL2 a als „rund −18" bei Loop 0,6 nannte). **Das Loop-Panel bekommt einen
Begrenzer am Ausgang** — derselbe Baustein `audio/MasterLimiter` wie im Composer, Schalter
*Limiter*, Vorgabe an, in der `.lvloop`; ein eigener Schritt 27e-2 nach dem Fader.
Verworfen: b (Bezug −17 LUFS — schützt nur die Probe, nicht die Summe, und alles wird
leiser), c (nichts am Ausgang — jede lauter gedrehte Gitarre übersteuert hart). Kippt, wenn
der Begrenzer an gezupften Instrumenten hörbar pumpt (Hörprobe Titanium nach 27c).

**Nachziehen der Loops** (S139, vorab gerechnet): von 221 Instrument-Mustern in 53
mitgelieferten Loops kämen 43 über Lautstärke 1 (bis 1,69, `sub_bass` in `house_demo`). Mit
dem Fader je Kanal geht es auf: 39 Kanäle bekommen einen Fader über 0 dB, höchstens
+4,5 dB; kein Muster liegt in zwei Kanälen mit verschiedenem Fader.

✅ **LL8 a** (Patrik S139): **Der Fader zuerst, ohne Oberfläche.** Neue Reihenfolge:
27e-1 (Fader je Kanal in Modell, `.lvloop` Fassung 11, Klang) → 27c (Volume bis +24 dB,
Creator in dB, Instrumente auf den Bezug, Loops nachziehen — was über 1 käme, geht in den
Fader des Kanals; `loop_werte.txt` neu, Diff prüfen) → 27d (Kits) → 27e-2 (Oberfläche des
Faders, zuerst die Skizze) → 27e-3 (Begrenzer am Ausgang, LL7 a) → 27f → 27g. Jeder Schritt
hinterlässt einen grünen Stand. Verworfen: b (Muster-Lautstärke bis +24 dB — eine dritte
Stelle, die anhebt; das Mischen bliebe am Muster), c (bei 1 kappen — 43 Muster bis 4,6 dB
leiser, gegen LL2 a).

✅ **LL9 a** (Patrik S139): **Die Abstände der Rollen, wie die Kits heute klingen — nach R128
gemessen**, als Median über die Kits (LUFS M max gegen die Kick): Snare +1,0, Clap −1,2,
Hat −2,4, Open hat +4,0, Ride −1,6, Crash +6,4, Tom +3,6, Perc +0,5, Rim −2,9, FX +2,6. 27d
setzt die Kick jedes Kits auf den Anker und jede andere Rolle auf ihren Median; `ZIEL_DB` in
`make_kits.py` bekommt die neuen Werte und das neue Maß. Verworfen: b (die Zahlen aus
`ZIEL_DB` als R128-Ziele — sie meinten das alte Maß; Hats −4,6 dB, Crash −6,4 dB, alle
Drum-Loops anders), c (neu aus Quellen — der Fader regelt die Mischung ohnehin).

**Vorab gerechnet zu 27d (S139):** die Kicks liegen heute bei rund −21 LUFS (M max eines
Schlags, je Kit −19,8 bis −22,4). Mit der Kick auf −13,4 bräuchten **94 von 114 Rollen ein
Volume über 1** (bis 4,5) — eine Kit-Rolle und eine Drum-Spur gehen nur bis 1. Mit dem Anker
−21,0 wären es 4 (bis 1,88), mit −19,0 28, mit −17,0 56. Dazu: das Momentary-Maximum eines
Schlags und das Short-term-Maximum der achtsekündigen Probe sind nicht dieselbe Skala.

✅ **LL10 a** (Patrik S139; ersetzt in LL4 a „Die Kick bekommt die Bezugslautheit der
Instrumente"): **Ein eigener Anker für die Drums, gemessen wie die Instrumente** — eine
Standardprobe für Drums (ein Takt, die Kick auf jedem Viertel), Short-term-Maximum; der Anker ist
der Median der heutigen Kits auf dieser Probe; jedes Kit so, dass seine Kick dort liegt, die
übrigen Rollen nach LL9 a auf ihren Median-Abstand (als Schlag gemessen). Volume bleibt bis 1;
was darüber käme (heute rund 4 Rollen), wird auf 1 gekappt und im Bericht genannt. Den Abstand
Drum-Anker gegen Instrument-Bezug misst 27d und schreibt ihn hierher; beim Mischen gleicht ihn der
Fader. Verworfen: b (Volume von Kit-Rolle und Drum-Spur bis +24 dB — zwei neue Fassungen, eine
dritte Stelle, die anhebt, Spitzen dauernd am Begrenzer), c (den Bezug der Instrumente auf die
Drums senken — gegen LL7 a, 27c noch einmal). Frage Patrik dazu: lässt sich das Kappen in den
Settings abschalten? (→ LL11)

✅ **LL11 a** (Patrik S139): **Zuerst mit dem Kappen bauen und messen**; der Bericht nennt
jede gekappte Rolle mit dem Abstand, der fehlt; danach je Rolle: so lassen oder in
`make_kits.py` einen lauteren Klang derselben Rolle. Ein Schalter in den Settings nicht —
das Kappen ist die Grenze des Modells (Volume einer Kit-Rolle und Drum-Spur bis 1), und eine
Einstellung, die die Bedeutung einer Datei ändert, liesse denselben Loop auf zwei Rechnern
verschieden laut klingen. Verworfen: b (Kit-Rollen bis +24 dB, `.lvkit` Fassung 2 — die
Drum-Spur müsste mit, die dritte Stelle, die anhebt).

**Wie 27d gebaut ist (S139):** `loop/Pegel`: `computeDrumProbe`, `measureDrumProbe` (der Schlag
auf jedem Viertel, zwei Takte bei 120 BPM und ein Takt Ausklang, wie ein Loop gerechnet,
Short-term-Maximum). `test_LoopKits.cpp`: der Fall „Loop Kits: Pegel" misst je Klang Schlag
(M max) und Drum-Probe (S max) bei Volume 1, legt sie mit `LUMIVIZ_KIT_LEVEL_FILE` ab und
prüft: jede Kick ±1 LU am Anker, jede Rolle ±1 LU an ihrem Median-Abstand zur Kick, außer einer
gekappten (Volume 1 und doch darunter — gemeldet). `make_kits.py`: `DRUM_ANCHOR_LUFS`,
`DISTANCE_DB` (LL9 a), `LEVELS` (Schlag, Probe), `--measurement <tsv>` trägt die Messung ein (beim
ersten Lauf den Anker) und schreibt die Kits; am Ende die gekappten Rollen. Zuerst in einer
Kopie gelaufen: in den `.lvkit` ändert sich nur `volume`. Die mitgelieferten Loops ändern sich
nicht — ihre Drum-Spuren tragen Klang und Volume selbst.

**Gemessen mit 27d:** **Drum-Anker −21,89 LUFS** (Median der Kicks auf der Drum-Probe vor 27d)
— der Bezug der Instrumente liegt **8,5 LU darüber**; das gleicht beim Mischen der Fader.
Gekappt (der Bericht des Tests, über 1 LU): `rock_n_roll` Crash (`lib:drs_crash_left`) 5,5 LU,
`strange` Snare (`lib:snap`) 5,4 LU, `lo_fi` Clap (`lib:snap`) 3,1 LU; dazu `electro` Hat
0,3 dB und `hand_drums` Perc 1 0,0 dB (unter der Toleranz). Offen nach LL11 a: je Rolle so
lassen oder einen lauteren Klang wählen.

✅ **LL12 a** (Patrik S139; Skizze A gezeigt): **Der Fader steht im Kopf jedes Kanals**, rechts
neben dem Namen — bei 0 dB matt, sonst gerahmt, ein stummer Kanal −∞. Senkrecht ziehen oder
das Rad in Schritten von 0,5 dB, mit Shift 0,1 dB; Doppelklick zum Tippen; Ctrl+Klick 0 dB;
über dem Wert der Zeiger ↕ und die Gesten in der Statuszeile; jede Änderung über Undo. Der Kopf
wird rund 50 px breiter. Verworfen: b (ein Feld Gain in der zweiten Zeile für den gewählten
Kanal, wie im Composer — Mischen braucht das Verhältnis aller auf einen Blick).

**Wie 27e-2 gebaut ist (S139):** die Basis `lumi::ui::Axis` hat `headerWidth()` (virtuell,
Vorgabe `kHeaderWidth` 96 — der Composer bleibt, wie er ist); `BarRuler` überschreibt sie mit
`kLoopHeaderWidth` 150. `BarRuler::faderField`, `setChannelGain` (ein Undo-Schritt, begrenzt),
`faderText` („+4.0 dB“, „0.0 dB“, „−∞ dB“), `faderHint`; Ziehen: 0,1 dB je Pixel in
Schritten von 0,5, mit Shift 0,02 je Pixel in Schritten von 0,1 — ein Zug ist ein Undo-Schritt,
der Klang ändert sich erst beim Loslassen; das Rad sammelt bis zur Raste; Doppelklick über
`lumi::ui::askText` (Komma, Minuszeichen, „dB“, „-inf“); das Signal `hint` füllt die
Zeile `loopClip`. Der Druck aufs Feld zieht nicht den Kanal (7b a bleibt am Namen).
`test_LoopArrangement.cpp`: ein Fall „Loop Fader 27e-2“ über Panel und Achse — Feld, Hinweis und
Zeiger, Ziehen (auch fein, bis −∞), Undo je Zug, Rad mit halber Raste, Ctrl+Klick, Grenze,
Doppelklick mit drei Eingaben; `LUMIVIZ_LOOP_FADER_IMAGE=<datei.png>` legt ein Bild ab
(angesehen). **Offen:** der Klang folgt beim Ziehen noch nicht live; der Name eines
ausgeschalteten Kanals wird mit „(off)“ früh gekürzt.

✅ **LL13 a** (Patrik S139; Skizze: der Schalter *Limiter* in der zweiten Zeile, vor *Scroll with
playhead*): **Der Limiter des Loops gilt nur, wenn das Loop-Panel den Loop spielt**; im Composer
gilt allein der Limiter der Komposition am Ausgang. Verworfen: b (je Loop-Clip ein eigener
Begrenzer im Composer — formte Loops, die in der Summe nicht übersteuern; zwei hintereinander
pumpen eher).

**Wie 27e-3 gebaut ist (S139):** `Loop::limiter` (Vorgabe an), in der `.lvloop` `limiter`
(Fassung 11, immer geschrieben, fehlt = an). Der `LoopPlayer` hängt beim Laden des Programms
`setMixerLimiter(m_mixer, m_loop.limiter)` an seinen Mixer — derselbe Baustein `audio/MasterLimiter`
wie im Composer; ändert sich der Loop beim Spielen, folgt er. Im Panel der Schalter *Limiter*
(`loopLimiter`) mit Tooltip, ein Undo-Schritt („Turn on/off limiter“). Tests: in
`test_LoopFader` die Datei, in `test_LoopPlayer` „Loop Limiter 27e-3“ (Papp-Engine: an, aus beim
Spielen, Start ohne), in `test_LoopArrangement` der Schalter mit Undo. Bild angesehen.

✅ **LL14 a** (Patrik S139; Skizze in drei Teilen; ersetzt in LL2 a „Das Fenster *Instruments*
zeigt beim Speichern …“ — gespeichert wird im Creator): **(1)** im Kopf des Creators ein Knopf
**Match** neben *Level*, darunter die Abweichung, nach jeder Änderung neu gemessen (*6.2 dB
louder than the other instruments*, innerhalb ±1 LU *as loud as the other instruments*); Match
setzt *Level* so, dass die Standardprobe −13,4 LUFS misst, ein Undo-Schritt. **(2)** Beim
Speichern (Save, Save as…), wenn es mehr als 1 dB abweicht: *Match and save*, *Save as it is*,
*Cancel*. **(3)** Im Fenster *Instruments* bei eigenen, die mehr als 1 dB abweichen, die
Abweichung neben dem Namen. Verworfen: b (nur Knopf und Anzeige — alte eigene blieben unbemerkt
schief), c (beim Speichern still angleichen — überschriebe Absicht).

**Wie 27f gebaut ist (S139):** `loop/Pegel`: `kReferenceToleranceDb` 1, `distanceToReference`,
`volumeAtReference` (leer bei der Art `drums` — sie folgen den Kits —, bei einer Sample-Schicht ohne
gemerkte Aufnahme und bei Stille). Creator: Knopf `creatorMatch`, Anzeige `creatorLoudness` rechts in
der Zeile Tuning (gelb, wenn es abweicht; eine eigene Zeile machte das Fenster zu hoch), gemessen 300 ms nach der letzten Änderung (`measureDistance`),
`match`, `askForLevel` (eine `QMessageBox` `creatorLevelQuestion` über
`lumi::ui::executeDialog`, Knöpfe `creatorLevelMatchSave`, `creatorLevelKeep`, Cancel) vor Save
und vor dem Namen bei Save as…. Fenster *Instruments*: eine zweite Spalte, gemessen beim Lesen
(`reread`), nur eigene; `distanceOf`. `test_LoopLevel.cpp`: ein Fall „Loop Pegel 27f“ —
Abweichung und Volume auf dem Bezug, Match im Creator (auch über 1), Drums, die Rückfrage mit
Cancel, so lassen, angleichen, danach keine Frage mehr, die Marke im Fenster;
`LUMIVIZ_MATCH_LEVEL_IMAGE=<datei.png>` legt zwei Bilder ab (angesehen). `test_LoopInstrumentEditor`
beantwortet die Rückfrage beim bestehenden Save mit *Save as it is*. **Offen:** ein eigenes
Instrument mit Sample-Schicht wird erst gemessen, wenn seine Aufnahme gemerkt ist (im Fenster
*Instruments* oft nicht — dann ohne Marke).

**Befund S149 (Meldung Patrik: das Fenster *Instruments* öffnet langsam, der Visualizer steht; im Code gelesen,
nicht gemessen):** `reread` rechnet für jedes eigene Instrument über `distanceToReference` eine ganze Standardprobe
(`computeStandardProbe`, „ohne den Tonspeicher gerechnet“) und misst sie nach R128 — synchron auf dem Thread der
Oberfläche, bei jedem Öffnen (`showInFront`), beim ersten Öffnen zweimal (Konstruktor und `showInFront`); gemerkt wird
nichts. Bei Patrik 11 eigene Instrumente (darunter 7 Shape-Schichten in einem und Saiten mit Strum). Der Visualizer
zeichnet auf demselben Thread.

✅ **IP1 a** (Patrik S149): **Die Abweichung im Fenster *Instruments* wird im Hintergrund gemessen und gemerkt.** Das
Fenster öffnet sofort mit dem Baum; ein Hintergrund-Thread (wie die Töne seit 29a) rechnet die Abweichungen, die
Spalte füllt sich, sobald ein Wert da ist. Gemerkt je Instrument unter `instrumentFingerprint` (wie im Tonspeicher) und
`kSoundRevision`: ein unverändertes Instrument wird nie zweimal gemessen, ein geändertes oder eine neue Klangfassung neu.
Der doppelte Aufruf beim ersten Öffnen entfällt. Ein Test belegt, dass das Öffnen nicht mehr misst und ein zweites
Öffnen den gemerkten Wert nimmt. Eigener Schritt vor 31c-6. Grund: nur so bleibt die Oberfläche beim Öffnen immer
frei — die Regel für Töne seit 29a; der Schlüssel macht den Wert genau dann ungültig, wenn er falsch wäre. Verworfen:
b (nur merken, synchron — das erste Öffnen nach dem Start blockiert weiter), c (Wert beim Speichern in die
`.lvinst` — eine abgeleitete Zahl, die mit der Klangfassung still veraltet). Kippt, wenn die Standardprobe aus einem
Hintergrund-Thread nicht sicher zu rechnen ist (etwa `sampleData`): dann die Samples vorher auf dem Thread der
Oberfläche holen, nur das Rechnen auslagern.

**Gebaut IP1 (S149):** `loop/Pegel`: `levelMeasurable` (aus `distanceToReference` herausgelöst), `rememberedDistanceToReference`
und `rememberedDistance` — gemerkt für das ganze Programm unter `instrumentFingerprint`, `kSoundRevision` und Rate, unter
einer Sperre; nicht gemerkt wird, was `levelMeasurable` ablehnt (eine Aufnahme kann später gemerkt sein);
`measuredDistanceCount` und `forgetRememberedDistances` für Tests. `InstrumentPalette`: der Konstruktor liest nur
(`lies(false)`), `reread`/`showInFront` nehmen Gemerktes sofort und geben den Rest einem `std::thread`
(`Measurement`: Abbruch, fertig, Ergebnis); ein Takt von 100 ms sammelt das Ergebnis ein und setzt nur die zweite Spalte
(`showDistances`, der Baum bleibt); `reread` während einer Messung bricht sie ab, der Destruktor ebenso (er wartet
höchstens ein Instrument); `isStillMeasuring`, `waitForDistances`. Die `sampleData` sind unter einer Sperre (seit 29a von
Threads benutzt) — der Kipppunkt trat nicht ein. Test „Loop Pegel IP1“ in `test_LoopLevel.cpp`: gebaut misst nichts,
`reread` kommt sofort zurück, die Spalte füllt sich über den Takt, ein zweites Fenster misst nicht noch einmal, eine
Änderung misst neu, ein Fenster stirbt mitten in der Messung; der Fall 27f wartet mit `waitForDistances`.
Release-clang `*Level*,*Palette*` 115 / 115; Testing-MSVC baut. Nicht gemessen: wie lange das Öffnen bei Patrik
vorher dauerte.

**Befund S158 (Meldung Patrik: *Edit instrument* und *Chords* dauern beim Flügel „ewig“; gemessen mit dem Messfall
„Loop Akkord Fenster S158“, `LUMIVIZ_OPEN_MEASUREMENT=1`, Release-clang):** Der Creator misst nach jeder Änderung
(Takt 300 ms) über `distanceToReference` im Vordergrund und ohne Merken — dieselbe Lücke wie vor IP1, nur im Creator.
`grand_piano`: Öffnen 163–384 ms, Messen **652–1900 ms**; `guitar` 39–45 ms, `house_piano` 19 ms. *Chords* allein:
das erste Öffnen 0,5 s (die mitgelieferten Akkorde werden einmal gelesen, gleich für jedes Instrument), danach mit dem
Flügel 2–3 ms — im Fall nicht langsam; welcher Weg bei Patrik dauert, ist offen.

✅ **CR1 a** (Patrik S158): **Der Creator misst wie das Fenster *Instruments* nach IP1 a: Gemerktes nimmt er sofort,
den Rest misst ein Thread; eine neue Änderung macht das laufende Ergebnis ungültig, solange gemessen wird, zeigt die
Zeile *Measuring loudness...*; dazu ein Fall in `test_LoopLevel`.** Grund: dieselbe Regel an der zweiten Stelle, an der
gemessen wird — Messung und Ergebnis an einem Ort, gleiches Verhalten. Verworfen: b (nur auf Knopfdruck messen — die
laufende Rückmeldung beim Bauen eines Instruments fiele weg). Kippt, wenn das Fenster beim Flügel trotz Thread merklich
hängt — dann ist der Rest das Öffnen selbst (bis 384 ms), eine eigene Frage.

**Gebaut CR1 (S158):** `kLevelRate` (44100) steht in `loop/Level.hpp` statt je einmal in Creator und Fenster — beide
finden denselben gemerkten Wert. `InstrumentCreator`: der Takt nach einer Änderung ruft `startMeasurement` — Gemerktes
(`rememberedDistance`) und nicht Messbares sofort, sonst ein `std::thread` (`Measurement`: Abdruck des Instruments,
Ergebnis, fertig) mit `rememberedDistanceToReference`; ein Takt von 100 ms (`checkMeasurement`) zeigt das Ergebnis, wenn
der Abdruck noch stimmt, sonst misst er das Instrument, wie es dann ist; eine Änderung während der Messung startet
keinen zweiten Thread. `measureDistance` (vor Match und Save, die den Wert brauchen) misst weiter im Vordergrund, jetzt
gemerkt. Die Standardprobe lässt sich nicht mitten im Rechnen abbrechen: der Destruktor wartet höchstens eine Messung
(beim Flügel bis rund 2 s). `isStillMeasuring`, `waitForDistance` für Tests. Test „Loop Pegel CR1“: die Oberfläche kommt sofort
zurück, der Takt zeigt das Ergebnis, ein zweiter Creator misst nicht noch einmal, eine Änderung mitten in der Messung,
Drums ohne Thread, der Creator stirbt mitten in der Messung. Release-clang `*Level*` 31 / 31, Editor, Palette, Chords
und Creator 32 / 32.

**27g (S139):** Hörprobe Titanium vorher und nachher (lokal unter
`.claude/handover/lautheit_s139/hoerproben/`), je Kanal gemessen: Guitar −45,2 → −34,3 LUFS
(+10,9), Pad −36,6 → −34,2, Bass −29,4 → −33,2, Piano −25,9 → −29,9, FX −37,1 → −39,0; Drums,
Chords und Lead gleich (Chords und Lead spielen eigene Instrumente des Loops, nicht
angeglichen). Der Abstand der Kanäle (ohne FX) schrumpft von 22,4 auf 11,5 LU; die Drums liegen
weiter vorn — das gleicht der Fader. Sichttest-Liste `.claude/handover/Sichttest_Lautstaerke.md`
(lokal; H, F, L, M, I, K, Urteile U1 bis U6). **Der volle Lauf steht aus** (Patrik S139).

**Wie 27e-1 gebaut ist (S139):** `Channel::gainDb` (`kChannelGainMinDb` −60 … `kChannelGainMaxDb`
+24; an der unteren Grenze still) und `gainFactor()` (0 dB = genau 1). `.lvloop` Fassung 11:
`gain` am Kanal, immer geschrieben; fehlt es, 0 dB; begrenzt beim Lesen. Im Klang: ein Schlag
ohne Effekte trägt den Fader selbst (`plane`), ein Clip mit Effekten trägt ihn am `Bus`
(`Bus::factor`) — der Klangerzeuger nimmt den Bus **nach** den Effekten mal den Fader, wie an
einem Mischpult; `compute` ohne Busse gibt ihn dem Schlag. Bei 0 dB rechnet alles Bit für Bit
wie vorher (mal 1). `test_LoopFader.cpp`: drei Fälle — Datei (immer geschrieben, Grenzen,
fehlt = 0 dB), Klang (+6,02 dB doppelt, −60 still, zwei Kanäle), nach den Effekten (mit
Distortion am Clip ist der Ausgang bei +6,02 dB genau das Doppelte); die Literale der Fassung
in sieben Testdateien auf 11. Keine Oberfläche (27e-2).

**Wie 27c gebaut ist (S139):** `Instrument::loudness` 0 … `kInstrumentLoudnessMax` (+24 dB), `.lvinst`
Fassung 13 (Literale in `tests/` nachgezogen), im Creator der Regler *Level* oben in Zehntel-dB
(−∞ … +24). `kInstrumentReferenceLufs` = −13,4 in `loop/Level.hpp`. Neu
`asset/loop/instrument_levels.py`: `LEVELS` (je Instrument alt, neu), `--measurement <tsv>` rechnet
aus der Messung von `test_LoopLevel` das neue `level` und schreibt alle Instrumente über
`instrument_catalog` (dessen `complete` setzt es — so übersteht es einen neuen Lauf jedes
Instrument-Skripts; **die Datei behält ihre Fassung**: das Programm liest `level` bis +24 dB in
jeder Fassung, und eine Fassung 13 behauptete Felder, die eine von einem Skript gebaute Datei
nicht trägt — ein erster Lauf hob 29 auf 13, `test_LoopArticulation` fand das fehlende
`inALegato`; das Programm selbst schreibt immer 13), `--loops` zieht jeden mitgelieferten Loop unter Fassung 11
nach (Muster × alt/neu, der Überschuss in den Fader auf zwei Stellen aufgerundet, `gain` an
jedem Kanal, Fassung 11). Zuerst in einer Kopie gelaufen und verglichen. Ergebnis: 87
Instrumente, 29 mit Volume über 1 (bis 5,55); 53 Loops, 24 Kanäle mit Fader über 0 dB
(bis +4,54). Nachgemessen: alle 87 bei −13,40 ± 0,002 LUFS. `loop_werte.txt` neu: die Loops
ändern ihre Summe um höchstens 0,0016 dB (Rundung), die Instrumente genau um ihren Faktor,
keine Länge ändert sich. Tests nachgezogen: in `test_LoopInstrument` gilt die Grenze „ein Ton
bleibt unter 0,75" nur noch für die Drums (bis 27d) — für die übrigen ist eine Spitze darüber
nach LL7 a kein Fehler am Instrument mehr, ihre Lautheit hält `test_LoopLevel` fest (eine
Grenze „ohne Volume unter 1" hielten auch die Drums und `super_saw` nie: ihr Volume gehört zum
Bau); Tests mit `organ` und `violin` setzen nicht mehr Volume 1 voraus. `test_LoopLevel.cpp`: ein Fall mehr — jedes Instrument ±1 LU am
Bezug, derselbe Bezug in Programm und Skript. **Offen:** Load instrument als Schichten
(`layersFrom`) legt das Volume des Instruments in die Schichten, deren *Level* bei 1 endet —
ein Instrument über 1 wird dabei leiser; die Kits (27d) spielen die Instrumente mit dem neuen
Pegel, bis 27d sie nachzieht.

✅ **LV1 a** (Patrik S185): **Kein mitgelieferter Loop kommt über −1 dBFS; die Loops mit Kern
bekommen die höchste Lautstärke bis 1, bei der das gilt.** Befund vorher: die Loops unter
`modelled_instruments/` lagen bei −32,2 LUFS (Median der 21 Loops der Nuancen) gegen −21,1 der
übrigen 49 — jeder trug die Lautstärke 0,3 (−10,5 dB), spielt aber nur ein Instrument. Kein
übriger Loop kam über −1,5 dBFS, der Begrenzer (Decke −0,1 dBFS, LL7 a) arbeitete bei keinem.
Ein gemeinsamer Hub von +10,5 dB hätte acht Nuancen (Trommeln, Clavinet: Spitze bis 31 dB über
der Lautheit) an den Begrenzer gebracht, bis 6,5 dB — genau an den lauten Stufen, die Takt 2
zeigt. Gebaut: Tafel `asset/loop/loop_volume.py` (gemessen, Ziel −1,05 dBFS, zwei Compiler
runden nicht gleich), Wächter `Loop Peak LV1 a` in `test_LoopValues.cpp` über alle mitgelieferten
Loops, zwei Durchläufe, ohne Begrenzer; Ausnahme `full/nocturne_demo` (NP2 a). Danach: Nuancen
−22,4 LUFS im Median (−32,4 Clavinet … −16,6 Celesta), Beispiele mit Kern −27,7 … −18,9; 17 von 26
Loops voll angehoben, die übrigen von ihrer Spitze begrenzt (Clavinet +3,1, Handtrommeln +4,8 …
+7,5, Ensemble +0,8 dB). Verworfen: b (gemeinsamer Hub — der Begrenzer an 8 Nuancen und 4
Beispielen, bis 8,8 dB), c (je Loop auf −21,1 LUFS — der Begrenzer bis 10,4 dB, die Unterschiede
zwischen den Instrumenten eingeebnet). Kippt, wenn die Loops der Nuancen vor allem dem Vergleich
der Lautheit dienen sollen (dann b). Dazu `alt = neu` für Kalimba, Wurlitzer und Clavinet in
`instrument_levels.py` (die Loops sind für den Bezug geschrieben; sonst hätte `--loops` nach einem
neuen Lauf der Skripte um bis 14,9 dB falsch nachgezogen).

## 4o. Muster, Clips und Spuren als Dateien (Stufe 33 — Entscheide Patrik S167)

**Wunsch Patrik (S167):** eigene Kreationen in anderen Loops wiederverwenden — ein Muster
(„alles, was im Pattern-Editor editiert wurde“, mit der Angabe des Instruments), ein Clip und
eine ganze Spur mit den Wiederholungen ihrer Clips, den Effekten und der Lautstärke. Kein Paket:
genannt wird, was das Muster spielt, mitgepackt wird nichts (dafür gibt es Publish).

### Die Entscheide

- **PE1** (Patrik): Speichern und Laden über Dateidialoge; Vorgabe ist der Benutzerordner
  (`patterns` für `.lvpattern`, `tracks` für `.lvtrack` und `.lvclip`), gespeichert und geladen
  werden kann überall. Keine eigene Liste, kein Fenster.
- **PE1-1 a:** Datensicherung mit zwei Bereichen *Patterns* und *Tracks*; Publish kennt die Arten
  `lvpattern`, `lvclip`, `lvtrack` und packt die genannten eigenen Instrumente, Kits und Samples
  mit wie bei einer `.lvloop`.
- **PE2 a:** Ein Muster aus einem anderen Raster oder einer anderen Taktart wird nach **Schlägen**
  umgerechnet: Noten landen auf dem nächsten Schritt, den Rest trägt `startOffset`/`endOffset`
  (zeitlich genau); Schläge eines Drum-Musters auf den nächsten Schritt, zwei auf einem werden
  einer (der lautere), der Import meldet, wie viele verschoben wurden; Takte aus den Schlägen,
  aufgerundet. Gleiches Raster: Bit für Bit unverändert.
- **PE3 b:** Die Clips einer `.lvtrack` behalten ihre Takte; der Import legt einen neuen Kanal an.
- **LC1 a:** `.lvclip` ist ein Clip als Baustein — sein Muster ganz, Wiederholungen, Effekte,
  *FX*, Expression, Freeze-Abdruck; Drum und Instrument; umgerechnet nach PE2 a, wenn das Raster
  abweicht.

### Was festliegt (von Claude gesetzt, S167)

- **Eine Quelle für das Format:** jede der drei Dateien trägt einen kleinen Loop —
  `{"format": "lumiviz-pattern" | "lumiviz-clip" | "lumiviz-track", "version": 1, "loop": <das
  Objekt einer .lvloop>}`. Geschrieben und gelesen mit `asJson`/`fromJson` des Loops, also mit
  jeder Fassung und Umstellung der `.lvloop` von selbst; Pfade eigener Dateien relativ zur Datei
  wie dort. Raster und Taktart stehen darin (`beatsPerBar`, `stepsPerBeat`); Tempo, Swing,
  Lautstärke und Limiter des kleinen Loops werden beim Import nicht übernommen.
  - `.lvpattern`: ein Muster, kein Kanal.
  - `.lvclip`: ein Kanal mit einem Clip ab Takt 0 und sein Muster.
  - `.lvtrack`: der Kanal (Name, an, Fader) mit allen Clips an ihren Takten und jedes Muster, das
    ein Clip nennt.
- **Später Wave-Muster** (Stufe 15): kommen als eigene Art des Musters in derselben Datei dazu,
  ohne neue Fassung der Hülle.
- **Namen:** steht im Ziel ein Muster gleichen Namens mit gleichem Inhalt, wird es mitbenutzt;
  mit anderem Inhalt bekommt das neue `_2`, `_3`, … wie *Keep both*.
- **Fehlt** ein genanntes Instrument, Kit oder Sample, meldet der Loop es wie beim Öffnen einer
  `.lvloop`.
- **Bedienung** (über die Menüs der Taktachse, Undo über den CommandBus):
  - am Clip: *Export pattern...* (seine Basis) und *Export clip...*;
  - am Kopf eines Kanals: *Export track...*;
  - auf einem freien Takt eines Kanals, neben *New drumkit clip*: *Import pattern...* (ein Clip
    mit einer Wiederholung) und *Import clip...*, beide ab diesem Takt in diesem Kanal; reicht
    der Platz bis zum nächsten Clip nicht, kommt der Clip in einen neuen Kanal (mit Meldung);
  - auf der freien Fläche, neben *Add channel*: *Import track...*.
- **Umrechnung im Clip:** die Expression-Kurve steht in Takten — umgerechnet über die Schläge wie
  das Muster; Start und Wiederholungen bleiben (PE3 b: Takt n bleibt Takt n).
- **Icons** `lumiviz_lvpattern`, `lumiviz_lvclip`, `lumiviz_lvtrack` aus
  `asset/img/logo/icons/build_lvfx2_icons.py`, im Stil von `lvchord`.

### Teilschritte (fest)

| Schritt | Inhalt | Stand |
|---|---|---|
| 33a | Modell und Datei: `loop/Exchange` — herauslösen (`patternFile`, `clipFile`, `trackFile`), schreiben, lesen, die drei Formate; Tests | erledigt 2026-10-30 (S167, `test_LoopExchange` 33a) |
| 33b | Umrechnung nach PE2 a: Noten mit Versatz, Drum-Zeilen, Akkord-Einträge, Spuren über der Zeit, Expression am Clip, Takte; Bericht der verschobenen Schläge; Tests mit Bezug | erledigt 2026-10-30 (S167, `convertGrid`, `test_LoopExchange` 33b) |
| 33c | Einsetzen: Namen (mitbenutzen oder `_2`), Ort (Takt und Kanal, neuer Kanal); Tests (Undo mit 33d) | erledigt 2026-10-30 (S167, `insertInto`, `test_LoopExchange` 33c) |
| 33d | Bedienung: die Menüs der Taktachse, Dateidialoge mit Benutzerordner als Vorgabe; Tests über die Taktachse mit Menü- und Dialogbeobachter, Bild | erledigt 2026-10-30 (S167, `test_LoopExchangeMenu`) |
| 33e | Datensicherung (zwei Bereiche), Publish (drei Arten), Icons | erledigt 2026-10-30 (S167, `test_PublishExchange`, Datensicherung 15 Bereiche) |
| 33f | Abschluss: Benutzerhandbuch §16 und §17, Doku, Sichttest-Liste; Bereich und voller Lauf unter beiden Compilern (neue Dateiarten, UF17-1 a) | erledigt 2026-10-31 (S167; voller Lauf je 1684 / 1685, rot nur `Kits 21c` wegen einer Arbeitsdatei unter `asset/loop` — nach KF1 a grün, Offene_Punkte §7) |

**Wie 33a–33c gebaut sind (S167):** `loop/Exchange.hpp` — die Hülle schreibt `asJson` des
kleinen Loops unter `loop` (Text wie eine `.lvloop`: `loopFileText`, neu in `Loop.hpp`), das
Lesen prüft Format, Fassung und Gestalt der Art. `convertGrid` arbeitet am kleinen Loop vor dem
Einsetzen; eine Note fällt auf den Schritt **an oder vor** ihrem Anfang (der Versatz ist nie
negativ), ein Drum-Schlag auf den nächsten, bei genau halbem Abstand den früheren (sonst fiele
der letzte Schlag hinter das Ende). `insertInto` vergibt erst alle Namen, dann nennen die Clips die
neuen — so trifft ein neuer Name (`Drums` → `Drums_2`) nie ein Muster der Datei, das selbst
`Drums_2` heißt (das wird `Drums_2_2`). Gleiche Schläge in anderer Taktart ergeben dasselbe
Muster und werden mitbenutzt.

**Wie 33d gebaut ist (S167):** in `BarRuler` die Einträge *Export pattern...* und *Export
clip...* am Clip (hinter *Freeze clip*, grau bei mehreren markierten), *Export track...* am
Kanalnamen, *Import pattern...* und *Import clip...* auf einem freien Takt, *Import track...*
auf der freien Fläche; dahinter `exportPatternToFile`, `exportClipToFile`, `exportChannelToFile`,
`importData`. Der Dialog schlägt `<UserFolder>/patterns` bzw. `tracks` mit dem Namen der
Basis oder des Kanals vor (`ownName`); fehlt die Endung, wird sie angehängt. Der Import geht
über `edited` und damit über Undo; markiert ist danach der eingesetzte Clip. Eine Meldung
erscheint nur, wenn es etwas zu sagen gibt: umgerechnet (mit der Zahl verschobener Schläge),
umbenannt, kein Platz und darum ein neuer Kanal, fehlende Dateien; eine falsche oder zu neue
Datei meldet sich als Warnung. In Tests: `BarRuler::setFileChoiceForTests`,
`setExchangeBaseForTests`; `LUMIVIZ_EXCHANGE_IMAGE=<datei.png>` legt ein Bild ab.

**Wie 33e gebaut ist (S167):** Datensicherung mit den Bereichen `patterns` („Patterns“) und
`tracks` („Tracks and clips“), jetzt 15. Publish kennt die Arten `Pattern`, `Clip`, `Track`
(`lvpattern`, `lvclip`, `lvtrack`; `package::exchangeKind`): gesammelt wird wie bei einem Loop
(`visitPatterns`, gemeinsam mit dem Loop), umgeschrieben ebenso (`rewritePatterns`), abgelegt
aber wie ein eigenes Ding unter `data/patterns` bzw. `data/tracks` mit Namen — der Empfänger
bekommt sie in seinen Benutzerordner, ohne nach einem Ort zu fragen. `Exchange` hat dafür
`exchangeText` und `exchangeFromText` (Bytes statt Datei). *Publish a file* bietet die drei
Endungen an. Icons `lumiviz_lvpattern.ico` (Noten einer Piano-Roll), `lumiviz_lvclip.ico` (ein
Clip mit der Naht zur Wiederholung), `lumiviz_lvtrack.ico` (eine Zeile mit drei Clips), in
`register_file_icons.ps1` eingetragen; das Skript in einer Kopie gelaufen, die übrigen Icons
Byte für Byte gleich.

## 4p. Wave-Clips (Stufe 15 — Entscheide Patrik S168; Skizze und Plan offen)

**Quellen** (S168 gesammelt, der Plan wird am Ende Stelle für Stelle dagegen abgeglichen): Q1 §3.2 Autotune als
Effekt am Clip; Q2 §3.2 Audio-Clip als dritte Art mit Autotune-Spur; Q3 §3.2 und `Spielweisen_Konzept.md` §4.4
„danach“ (nach Freeze, *Bounce* F1 c); Q4 Stufentabelle Zeile 15; Q5 §4h `loop/Grundton`; Q6 §4o Wave-Muster in
derselben Hülle; Q7 Spielweisen §4.3 F1 a–F5 a; Q8 Spielweisen WX1 a, WX2 a; Q9 Spielweisen SF3 a, SF5 d,
`TimeLane.hpp`; Q10 Talkbox braucht Wave-Clips (Patrik S167). Recherche zu Dehnen, Tonhöhe und Messung:
[`modellierung/wave-clips/recherche/2026-10-31_S168_dehnen_tonhoehe_messung.md`](../modellierung/wave-clips/recherche/2026-10-31_S168_dehnen_tonhoehe_messung.md).

### Die Entscheide

- **WV1 a — Zielbild:** Stufe 15 umfasst B1–B8, in festen Teilstufen bis zum Abschluss: B1 Wave-Muster als dritte
  Art (Clip, Wiederholungen, Effekte und Expression am Clip); B2 Bearbeiten ohne Eingriff in die Datei (Ausschnitt,
  Gain, Blenden, Lage); B3 dem Tempo folgen; B4 Tonhöhe (Verlauf messen, Autotune-Spur, Pitch-Kurve); B5 Aufnahme in
  einen Wave-Clip; B6 *Bounce*; B7 Steuersignal aus einem Kanal (der Weg für die Talkbox; die Talkbox selbst ist eine
  eigene Stufe); B8 Austausch, Datensicherung, Publish. Reihenfolge: B1+B2+B8, B4, B3, B5 und B6, B7.
- **WV1-1 a mit Zusatz Patrik — Tempo:** ein Wave-Clip spielt seine Datei im Original (Vorgabe). Das Wave-Muster trägt
  ein **Bezugstempo** (beim Einfügen das Tempo des Loops); *Set reference to loop tempo* übernimmt das jetzige Tempo,
  von Hand lässt es sich eingeben. **Follow tempo** am Muster (aus als Vorgabe) dehnt auf das Tempo des Loops, ohne
  die Tonhöhe zu ändern, jederzeit ein- und ausschaltbar.
- **WV2 a — Datei:** ein Wave-Muster nennt seine Tondatei wie eine Sample-Schicht (`user:<name>` unter `samples`,
  `lib:<name>`, sonst Pfad); beim Einfügen die Frage aus S2 a mit demselben Merker; Aufnahmen landen unter `samples`;
  Publish packt mit, die Datensicherung sichert im Bereich Samples. Eine Datei kann Sample-Schicht und Wave-Clip
  zugleich sein.
- **WV3 a — Länge, Ausschnitt, Lage:** Länge in **Takten** (beim Einfügen aus der Länge bei Bezugstempo, aufgerundet);
  Ausschnitt `start`/`end` in **Sekunden der Datei**; Lage `offset` in **Schritten** ab dem Anfang des Musters, auch
  negativ (Auftakt, hörbar ab dem Musteranfang). Was über das Musterende reicht, wird dort mit *Fade out*
  abgeschnitten; jede Wiederholung beginnt neu; der Nachklang der Effekte am Clip bleibt. Grenze für Wave-Muster
  **512 Takte** (von Claude gesetzt); die übrigen Muster behalten 64.
- **WV4 a — Spuren der Tonhöhe:** *Pitch* und *Expression* wie im Instrument-Muster (`TimeLane`, in Schritten);
  dazu die Spur **Autotune** aus **Zielnoten**: Abschnitte mit Anfang und Ende in Sekunden der Datei und Zielton
  (MIDI und Cent) über der gemessenen Kurve. **Detect notes** schlägt sie aus der Messung und einer gewählten
  **Tonart** (Grundton und Skala, oder chromatisch) vor; verschieben, teilen, verbinden, löschen wie Noten. Je
  Abschnitt **Strength** (0–100 %) und **Speed**, Vorgabe am Muster. Ohne Abschnitt klingt der Ton wie gesungen.
  Vor dem Bau der Spur ein Messfall an echtem Gesang.
- **WV5 a — Steuersignal:** ein Baustein der Effektreihe eines Clips kann einen **Kanal** als Steuersignal nennen,
  abgegriffen **vor Fader und Schalter** (ein ausgeschalteter Kanal steuert weiter). Genannte Kanäle rechnet der
  Rechenkern zuerst; ein Kreis wird beim Richten erkannt, der Baustein bleibt ohne Steuersignal, mit Zeile im Bericht.
  In den Abdruck (Freeze) eines Clips mit Steuersignal geht der Abdruck jedes Clips des genannten Kanals ein. In
  Stufe 15 nur der Weg, belegt mit einem Prüfbaustein im Test.
- **WV6 a — Verfahren:** eine eigene Schnittstelle `TimeStretcher` (Dauer und Tonhöhe je Block) mit zwei Umsetzungen:
  **Signalsmith Stretch** (MIT, header-only, unter `externals/`, fester Seed, `std::mt19937`) für jedes Material und
  das Dehnen; ein **eigenes TD-PSOLA** für einstimmigen Gesang. Am Wave-Muster **Pitch method**: *Voice* (PSOLA) oder
  *General* (Signalsmith), Vorgabe *General*; *Detect notes* schlägt *Voice* vor, wenn die Messung durchgehend einen
  Ton findet. Den Tonhöhenverlauf misst ein **eigener Nachbau von pYIN** (Mauch & Dixon 2014) auf `loop/Grundton`; er
  liefert auch die Marken für PSOLA. Vor der Spur Autotune ein **Prüfstein**: beide Umsetzungen an gerechneten
  Stimmen mit bekannten Formanten (Formantlage vorher/nachher, Fehler der Zieltonhöhe in Cent, Rechenzeit, Gleichheit
  MSVC/clang), Hörproben an Patrik. Ohne Vorteil für PSOLA gilt b (nur Signalsmith), ohne neue Frage.
- **WV7 a — Bounce:** *Bounce to wave clip* am Drum- und Instrument-Clip rechnet wie *Export audio…* und Freeze
  (F3 a, alle Wiederholungen, Nachklang wie dort bis unter −96 dB — berichtigt mit BC1 a, vorher „bis −60 dB“ —, nicht
  über den Anfang des nächsten Clips im Kanal). Die WAV wird
  ein eigenes Sample (WV2 a); das Wave-Muster: Länge des Clips plus Takte des Nachklangs, Bezugstempo = Tempo des
  Loops, *Follow tempo* aus. Der Clip wird **an seinem Ort ersetzt** (eine Wiederholung, keine Effekte, keine
  Expression — beides ist eingerechnet). Das Wave-Muster merkt sich die **Herkunft** als kleinen Loop in der Hülle
  aus §4o; weicht das gleichnamige Muster ab, zeigt der Clip **source changed**, das Menü **Bounce again** und
  **Revert to source**. Das ursprüngliche Muster bleibt im Loop.
- **RS1 a — Raster und Swing:** *Beats per bar*, *Steps per beat* und *Swing* stehen im **Kopf des Loop-Panels**
  neben BPM und gehen aus dem Drum-Editor heraus; die Editoren zeigen das Raster nur an (Tooltip „Set in the Loop
  panel“). Erster Teilschritt von Stufe 15. Befund dazu: Swing wirkt heute auf Drum-Schritte **und** Noten
  (`ComputeCore.cpp:154–159`, `StringPlan.cpp:335`), nicht nur auf das Drumkit.
- **RS1-1 a — Swing je Muster:** Drum- und Instrument-Muster tragen **Swing offset** in Prozentpunkten (−100 … +100,
  Vorgabe 0); gespielt wird Loop-Swing + Offset, begrenzt auf 0–100 %; der Editor zeigt beides. In der Datei
  `swingOffset` am Muster, immer geschrieben; fehlt es, gilt 0 (alte Loops Bit für Bit gleich). Beim Austausch (§4o)
  nimmt das Muster seinen Offset mit. Wave-Muster haben keinen. Beleg: KTH, „Ensemble Swing“ (Messung Friberg &
  Sundström, *Music Perception* 19(3), 2002): „in medium tempi, the drummers swing ratio is always higher than 2
  (triple feel) and the soloists' swing ratio is always lower than 2“. Nicht entschieden: ein Zeitversatz je Muster
  (*laid back*), eigene Frage bei Bedarf.
- **RS2 a:** RS1 a und RS1-1 a werden als eigener Teilschritt **15a** vor der übrigen Planung gebaut.
- **SK15a-1 a — Skizze 15a gebilligt:** im Loop-Panel in der zweiten Zeile direkt hinter BPM *Beats per bar*,
  *Steps per beat*, *Swing*; in **beiden** Editoren unter dem Kopf dieselbe Zeile — links grau „Grid of the loop:
  4 beats per bar · 4 steps per beat · swing 20 %“ (Tooltip „Set in the Loop panel“), rechts **Swing offset**
  (−100 … +100) mit „plays …“; im Instrument-Editor unter der Zeile Instrument, vor Strum und Lanes.

- **SK15-1 a — Skizze der Wave-Clips gebilligt (S168):** ein eigenes Fenster **Wave editor** wie Drum- und
  Instrument-Editor (ein Fenster, die Basis wechselt darin, Undo über den CommandBus; Ausschnitt und Lage gehören
  zum Muster, darum nicht am Clip in der Taktachse — verworfen b):
  - **Kopf:** Base (mit „used by n clips“), Fit, Bars, Play pattern, FX, Peak.
  - **Zeile Datei:** File (Nennung, Länge, Rate, Kanäle), **Browse...**, **Record...**, **Edit sample...** (das
    Fenster *Record sample*, Stufe 17), **Gain** (dB), **Fade in**, **Fade out** (ms).
  - **Zeile Tempo:** **Reference tempo**, **Set to loop tempo**, **Follow tempo** (mit Hinweis „plays 1.25× as fast
    when on“), **Pitch method** (*General* / *Voice*, WV6 a).
  - **Zeile Raster:** die RasterZeile (grau „Grid of the loop …“), ohne Swing offset.
  - **Fläche** über einem Taktlineal: oben **Expression** und **Pitch** wie im Instrument-Editor (in Schritten); in der
    Mitte die **Welle** — der Ausschnitt an zwei Griffen (Sekunden der Datei), die ganze Welle verschoben für die Lage
    (rastet in Schritten, mit Shift Bruchteile), der Teil der Datei außerhalb grau; unten **Autotune** — die gemessene
    Tonhöhe gestrichelt, darüber die Zielnoten als Kästen mit Zielton, Cent und Strength (ziehen, teilen mit
    Ctrl+Klick, verbinden, Entf), darunter Key, Skala, **Detect notes**, Strength, Speed und der Haken *Selected
    section only*.
  - **Taktachse:** der Wave-Clip zeigt seine Wellenform; Marken ♪ (Autotune hat Abschnitte), ~ (Follow tempo an),
    *source changed* (nach Bounce, WV7 a). Auf einem freien Takt **New wave clip...** (Datei wählen, Frage nach
    S2 a) und **Record wave clip...**; am Drum- und Instrument-Clip **Bounce to wave clip**.
  - Von Claude gesetzt (mit der Skizze gebilligt): die Menüeinträge, die Marken, *Edit sample...*, Gain und Blenden
    am Muster, Shift für Bruchteile, *Selected section only*.

- **WV8 a — vorab gerechnet:** ein Wave-Muster wird im Hintergrund gerechnet wie die Töne (Stufe 29) — Ausschnitt
  mit Gain und Blenden, gedehnt bei *Follow tempo* auf das Tempo des Loops, in der Tonhöhe nach Autotune und
  Pitch-Spur — und liegt als Klang `wave:<abdruck>` im Tonspeicher (Abdruck aus dem Inhalt der Datei, den Feldern
  des Musters, Tempo und Raster des Loops, wo sie wirken, und der Klangfassung). Der Rechenkern spielt ihn je
  Wiederholung ab Musteranfang + Lage, am Musterende mit *Fade out* geschnitten; Expression und die Kurve am Clip
  wirken beim Abspielen wie bei den Tönen. Während eine neue Fassung gerechnet wird, spielt die bisherige; beim
  ersten Öffnen „Preparing sounds… n / m“. Ohne Dehnen und Tonhöhe nur dekodiert und geschnitten. Die Messung mit
  pYIN je Datei einmal, gemerkt unter dem Inhalts-Hash (Arbeitsspeicher und eine kleine Datei im Benutzerbereich
  neben `frozen`). Grund: eine fertige Wellenform ergibt an jeder Stelle dieselben Werte (`test_LoopCore`), pYIN
  braucht die ganze Datei, und Freeze, Export und Bounce nehmen dieselbe Rechnung. Verworfen b (beim Abspielen:
  der Anfang klänge nach einem Sprung anders, zwei Rechenwege). Kippt, wenn der Prüfstein aus WV6 a lange
  Rechenzeiten zeigt — dann eine Vorschau des Ausschnitts während des Rechnens (eigene Frage nach der Messung).
- **WV9 a — Autotune nur als Spur:** Autotune gibt es nur als Spur am Wave-Muster (WV4 a), keinen Baustein in der
  Effektreihe. Q1 und die Zeile in §4j („Autotune käme später als weiterer Baustein am Clip“) gelten damit als
  erfüllt: die Spur mit *Detect notes* und Tonart verhält sich wie das klassische Autotune, Strength 100 % und
  Speed 0 geben die bekannte Klangfarbe. Grund: eine erkennbare Tonhöhe gibt es nur am Wave-Muster mit einer Stimme;
  ein Baustein dort wäre eine zweite Ablage derselben Korrektur, und nach anderen Effekten (Hall, Verzerrung) misst
  die Tonhöhe am schlechtesten. Kippt, wenn Autotune ein Signal ziehen soll, das erst im Clip entsteht (etwa die
  Ausgabe der Talkbox) — dann ein Baustein mit der Talkbox-Stufe.
- **ST1 a — der Prüfbaustein ist ein echter Baustein Sidechain (S171):** der Pegel des Clips sinkt, wenn der
  genannte Kanal laut ist — Regler *Channel*, *Depth* (dB), *Attack*, *Release*, im Fenster *Clip effects*, in der
  Datei `type: "sidechain"` mit `channel`, `depth`, `attack`, `release`; Tests über das Fenster, Bild, Handbuch §16,
  Sichttest in 15m. Grund: er belegt den Weg an einem Baustein, wie ihn die Talkbox haben wird (Datei, Fenster,
  Abdruck, Freeze), hörbar im Programm; eine Art nur für Tests wäre Prüfcode im Programm mit Sonderregeln in Datei,
  Fenster und Austausch. Verworfen b (eine Art `ClipPruefung`, nie angeboten, nie geschrieben).
- **ST2 a — der Kanal hat eine feste Kennung (S171):** jeder Kanal trägt `id` (ganze Zahl, eindeutig im Loop, immer
  geschrieben, `.lvloop` **Fassung 17**); `sanitize` vergibt fehlende in der Reihenfolge der Kanäle. Der Baustein nennt
  die Kennung; Umbenennen und Verschieben ändern nichts. Kommt ein Clip über `.lvclip`/`.lvtrack` in einen anderen
  Loop und die Kennung fehlt dort, bleibt der Baustein ohne Steuersignal, mit Zeile im Bericht. Grund: nur hier
  stimmt der Verweis von selbst — bei Name (b) oder Stelle (c) müsste jede Stelle, die Kanäle ändert, Verweise
  nachziehen, und doppelte Namen blieben mehrdeutig. Verworfen b (Name), c (Stelle).

### Was festliegt (von Claude gesetzt, S168)

- **Modell:** `PatternKind::Wave`. Ein Wave-Muster trägt `bars`, `datei` (Nennung wie eine Sample-Schicht, WV2 a),
  `start`/`end` (Sekunden der Datei; `end` 0 = bis zum Ende), `offset` (Schritte, mit Bruchteil, auch negativ),
  `gainDb`, `fadeInMs`, `fadeOutMs`, `referenceBpm`, `followsTempo`, `pitchKind` (*General* / *Voice*), `timeLanes` (nur
  Expression und Pitch), `autotune` (Grundton, Skala, Strength, Speed als Vorgabe; `sections` je Anfang und Ende in
  Sekunden der Datei, Zielton als MIDI-Nummer und Cent, eigene Strength und Speed) und `herkunft` (nach *Bounce*: der
  Ursprungsclip als kleiner Loop in der Hülle aus §4o, sonst leer). Kein `swingOffset` (RS1-1 a), keine Spuren
  Sustain, Sostenuto, Vibrato.
- **Datei:** `.lvloop` **Fassung 16**, `kind: "wave"`, alle Felder immer geschrieben. Die Hüllen aus §4o tragen
  Wave-Muster ohne eigene Fassung (Q6). `convertGrid` (§4o) rechnet `offset`, Takte und die Spuren nach Schlägen um;
  Ausschnitt und Autotune stehen in Dateizeit und bleiben.
- **Grenzen:** Takte 1 … 512 (WV3 a); Gain −60 … +24 dB wie der Fader; Blenden 0 … 10 000 ms; Bezugstempo wie BPM
  (20 … 400); Strength 0 … 1; Speed 0 … 500 ms; Abschnitte höchstens 4096.
- **Klänge:** `soundNames` nennt je Wave-Muster und wirksamem Stand einen Klang (WV8 a) — seit 15c `wave:<werte>|<datei>`
  statt `wave:<abdruck>` („Wie 15c gebaut ist“); er geht in den Freeze-Abdruck ein wie die Klänge der Instrumente
  (FZ2 a).
- **Prüfung je Teilschritt** nach UF17-1 a: voller Lauf bei 15b (neue Dateifassung), 15c (Rechenkern), 15f (neues
  External), 15m (Abschluss); sonst eng unter Release-clang, beide Compiler gebaut.
- **Modell der Sitzungen:** Bau nach diesem Plan mit Opus. Fable-Kandidat: die Auswertung des Prüfsteins 15h, wenn
  die Zahlen keine klare Wahl ergeben (Merkmal 1 oder 3).

### Teilschritte (fest)

| Schritt | Inhalt | Stand |
|---|---|---|
| 15a | Raster und Swing im Kopf des Loop-Panels, Swing offset je Muster (RS1 a, RS1-1 a, SK15a-1 a): Modell, `.lvloop` Fassung 15, Rechenkern und Saitenplan, Panel, beide Editoren, Tests, Handbuch | erledigt 2026-10-31 (S168; voller Lauf 1688 / 1688 unter Release-clang und Testing-MSVC) |
| 15b | Modell und Datei des Wave-Musters (B1): `PatternKind::Wave`, alle Felder aus „Was festliegt“, `.lvloop` Fassung 16, `sanitize`, Hüllen aus §4o, `convertGrid`; Tests ohne Ton | erledigt 2026-11-01 (S169; voller Lauf 1693 / 1693 unter Release-clang und Testing-MSVC) |
| 15c | Rechnen ohne Dehnen und Tonhöhe (B1, B2, WV8 a): dekodieren, Ausschnitt, Gain, Blenden, Lage, Fade out am Musterende; Klang `wave:<abdruck>` im Tonspeicher über den Tonauftrag; der Rechenkern spielt ihn je Wiederholung, Expression und Kurve am Clip beim Abspielen; Freeze, Export audio und der Loop im Composer; Tests gegen von Hand gerechnete Abtastwerte | erledigt 2026-11-01 (S169; voller Lauf 1698 / 1698 unter Release-clang und Testing-MSVC) |
| 15d | Fenster **Wave editor** nach SK15-1 a, ohne Autotune und ohne Follow tempo (beide grau mit Hinweis): Kopf, Zeile Datei, Zeile Tempo, RasterZeile, Welle mit Griffen und Lage, Spur Expression; Tests über das Fenster, Bild | erledigt 2026-11-01 (S169; eng unter Release-clang, beide Compiler gebaut) |
| 15e | Taktachse und Austausch (B1, B8): *New wave clip...*, die Wellenform am Clip, Marken; Edit base und Doppelklick öffnen den Wave editor; Datensicherung und Publish (die Dateien als Samples, WV2 a), `.lvpattern`/`.lvclip`/`.lvtrack` mit Wave-Mustern; Tests über Taktachse und Panel | erledigt 2026-11-01 (S169; eng unter Release-clang, beide Compiler gebaut) |
| 15f | Die Schnittstelle `TimeStretcher` mit **Signalsmith Stretch** (WV6 a): External unter `externals/` mit eigener `Include.cmake`, fester Seed und `std::mt19937`, CREDITS und Notices; Tests gegen die Schnittstelle mit Bezugswerten, Gleichheit zwischen MSVC und clang geprüft; die Spur **Pitch** wirkt (*General*) | erledigt 2026-11-01 (S169; voller Lauf 1719 / 1719 unter Release-clang und Testing-MSVC) |
| 15g | Der Tonhöhenverlauf mit **pYIN** (eigener Nachbau nach Mauch & Dixon 2014 auf `loop/Grundton`), gemerkt je Datei (WV8 a); Tests an gerechneten Tönen mit Gleiten und Vibrato; **Messfall an echtem Gesang** (Quelle siehe unten) | erledigt 2026-11-01 (S169; eng unter Release-clang und Testing-MSVC, Messfall an vocadito) |
| 15h | **TD-PSOLA** als zweite Umsetzung von `TimeStretcher` (*Voice*) und der **Prüfstein** (WV6 a): gerechnete Stimmen mit bekannten Formanten, Formantlage vorher/nachher, Fehler der Zieltonhöhe in Cent, Rechenzeit, MSVC/clang; Hörproben an Patrik; Bericht unter `docs/modellierung/wave-clips/proben/`. Ohne Vorteil für PSOLA fällt *Voice* weg (WV6 a b) | erledigt 2026-11-01 (S170; eng unter Release-clang und Testing-MSVC, Bericht `proben/S170_pruefstein_15h.md`) |
| 15i | Die Spur **Autotune** (WV4 a, WV9 a): Rechnung (Zielnoten, Strength, Speed, mit der Pitch-Spur zusammen), *Detect notes* mit Tonart, die Spur im Wave editor mit Zielnoten über der gemessenen Kurve, Marke ♪; Tests über das Fenster | erledigt 2026-11-01 (S170; eng unter Release-clang und Testing-MSVC) |
| 15j | **Follow tempo** (B3, WV1-1 a): Bezugstempo, *Set to loop tempo*, Dehnen auf das Tempo des Loops, Marke ~; Tests mit Tempowechsel des Loops | erledigt 2026-11-01 (S170; eng unter Release-clang und Testing-MSVC) |
| 15k-1 | **Aufnahme** (B5, WV10-1 a, WR1 a, SK15k-1 a; vor 15f gebaut): die Aufnahme an der Wiedergabe (Stelle in der Uhr, unabhängig von Wave-Clips), *Measure latency* je Paar aus Ein- und Ausgang; *Record wave clip...* bei laufendem Loop auf Taktgrenzen mit Einzählen, und *Record...* im Wave editor über das Fenster *Record sample*; Tests | erledigt 2026-11-01 (S169; eng 92 / 92 unter Release-clang und Testing-MSVC) |
| 15k-2 | **Bounce** (B6, WV7 a, BC1 a): *Bounce to wave clip* mit Nachklang wie Freeze, Herkunft, *source changed*, *Bounce again*, *Revert to source*; Tests | erledigt 2026-11-01 (S170; eng unter Release-clang und Testing-MSVC) |
| 15l | **Steuersignal** (B7, WV5 a): ein Baustein nennt einen Kanal, abgegriffen vor Fader und Schalter, genannte Kanäle zuerst, Kreis erkannt, Abdruck mit dem Kanal; ein Prüfbaustein im Test (die Talkbox ist eine eigene Stufe) | erledigt 2026-11-02 (S171; voller Lauf 1753 / 1753 unter Release-clang und Testing-MSVC) |
| 15m | Abschluss: Benutzerhandbuch §16 und §17, Sichttest-Liste, Bereich und voller Lauf unter beiden Compilern | erledigt 2026-11-02 (S171; voller Lauf 1753 / 1753 unter Release-clang und Testing-MSVC) |

**Wie 15b gebaut ist (S169):** `loop/WavePattern.hpp` trägt `WaveSpec` (am Muster als `Pattern::wave`, bei den
anderen Arten die Vorgabe), `Autotune` mit `AutotuneSection`, `PitchKind`, `Scale` (chromatisch, Dur, Moll — in
der Datei beim Namen, eine weitere Skala braucht keine neue Fassung) und `Origin` (der kleine Loop geteilt und
unveränderlich, gleich heißt inhaltsgleich). Von Claude gesetzt: Cent des Zieltons −50 … +50; Vorgabe am Muster
Strength 100 %, Speed 20 ms; die Lage reicht höchstens eine Musterlänge in jede Richtung; ein Ausschnitt mit `end` ≤
`start` reicht bis zum Ende; überlappende Abschnitte rücken wie Clips. `maxBars(art)` gilt in `sanitize`,
`convertGrid` und `setPatternBars`. In der `.lvloop` (Fassung 16) `kind: "wave"` mit `file`, `start`, `end`, `offset`,
`gain`, `fadeIn`, `fadeOut`, `referenceBpm`, `followTempo`, `pitchMethod`, `lanes`, `autotune` (`key`, `scale`,
`strength`, `speed`, `sections` je `[anfang, ende, ziel, cent, strength, speed]`) und `origin` (die Hülle einer
`.lvclip` über `exchangeToJson`/`exchangeFromJson`, leer `{}`); kein `swingOffset`. Fehlt die Datei, meldet der
Bericht sie wie bei einer Drum-Spur; was in der Herkunft fehlt, erst *Bounce again*. Ein Wave-Muster klingt noch
nicht (keine Klänge, keine Stimmen) und öffnet keinen Editor. Tests: `test_LoopWavePattern` (fünf Fälle).

**Wie 15c gebaut ist (S169):** `loop/WaveSound.hpp` — `WaveSound` (Datei, Ausschnitt, Lage und Länge in ms, Gain,
Blenden), `waveSoundOf(loop, muster)`, `computeWave`, `waveNeededSeconds`. **Abweichung von „Was festliegt“ (von
Claude gesetzt, darum hier vermerkt):** der Klang heißt nicht `wave:<abdruck>`, sondern `wave:<start>,<ende>,<versatz>,
<länge>,<gain>,<fadeIn>,<fadeOut>|<datei>` — wie ein Audio (`inst:…`) beschreibt der Name den Klang ganz, und der
Schlüssel im Tonspeicher nimmt den Stand der Datei dazu (`soundKey`, wie bei jeder Klangdatei). Grund: mit einem
reinen Abdruck wüsste der Tonauftrag nicht, was er rechnen soll (nur Namen kommen bei ihm an), und `soundNames` müsste
jede Datei lesen. Was in 15c nicht klingt (Bezugstempo, *Follow tempo*, *Pitch method*, Autotune, Herkunft), steht nicht
im Namen; 15f bis 15j nehmen ihre Felder dazu. Gerechnet wird ab dem Anfang des Musters, eine Wiederholung lang:
Abtastwert k ist k + round((start − versatz) · rate) der Datei, hörbar vom Anfang des Ausschnitts (oder des Musters)
bis zum Ende des Ausschnitts, der Datei oder des Musters; Gain wie der Fader (an der unteren Grenze still), beide
Blenden linear in Abtastwerten am Anfang und am Ende des Hörbaren. Der Tonauftrag dekodiert je Klang so viel der
Datei, wie er braucht (`waveNeededSeconds`), und legt ihn in den Tonspeicher. `plane`: je Kanal eine Stimme, je
Wiederholung ein Schlag am Anfang des Musters, ohne Swing und Panorama, mit Expression des Musters und am Clip (e²);
Bus und Effekte wie bei den anderen Arten. Freeze: im Abdruck die Datei als Inhalt (`verweis`), die Herkunft geht
nicht ein; Export audio und der Loop im Composer nehmen denselben Weg über `soundNames`. Tests: `test_LoopWaveSound`
(fünf Fälle, bei 1000 Hz von Hand nachgerechnet).

**Wie 15d gebaut ist (S169):** `loop/WaveEditor.hpp` — `WaveEditor` (das Fenster) und `WaveCanvas` (Lineal, Spur
Expression, Welle, Spur Autotune), dazu `waveImageOf` (Spitzen je 256 Abtastwerte bei 22 050 Hz; Rate und Kanäle aus
dem Kopf einer WAV, sonst nur die Länge). Wie Drum- und Instrument-Editor meldet er jede Änderung mit `edited`
(ein Schritt für Undo) und bekommt die Fassung mit `setLoop` zurück; die Lage des Fensters merkt er unter
`loop/waveEditorGeometry`. Von Claude gesetzt (in der Skizze nicht festgelegt): beim Ziehen der linken Kante rückt
die Lage mit, der Ton bleibt, wo er ist; die rechte Kante hinter das Ende der Datei gezogen heißt „bis zum Ende“
(`end` 0); die Spur Expression mit denselben Gesten wie im Instrument-Editor (Klick setzt auf den Schritt, Alt frei,
Doppelklick nimmt weg, Menü *Delete point* / *Clear lane*); der Rest der Datei matt, außerhalb des Musters schraffiert.
Grau mit Hinweis: *Follow tempo* (15j), *Record...* (15k), die Spur Autotune (15i); *Pitch method* steht und wird
gespeichert, wirkt aber erst mit 15f. *Edit sample...* ist nur für ein eigenes Sample hell und meldet
`sampleBearbeitenVerlangt` — das Loop-Panel schließt es mit 15e an, ebenso den Editor selbst (Edit base,
Doppelklick) und den Dekodierer. Die Rasterzeile kann ohne Swing offset stehen (`GridRow(…, false)`). Tests:
`test_LoopWaveEditor` (drei Fälle über das Fenster, mit Mausereignissen); `LUMIVIZ_WAVE_EDITOR_IMAGE=<datei.png>` legt ein
Bild ab.

**Wie 15e gebaut ist (S169):** `newWaveClip` in `Editing.hpp` — die Basis heißt nach der Datei (vergeben:
„voc 1“ …), ihre Länge aus der Datei bei Bezugstempo (= Tempo des Loops), aufgerundet auf Takte (unbekannt: 4);
reicht der Platz im Kanal nicht, kommt der Clip in einen neuen Kanal am Ende, benannt nach der Basis (von Claude
gesetzt, wie *Import pattern...*). In der Taktachse auf einem freien Takt *New wave clip...* direkt hinter *New
instrument clip* (hell, wenn dort ein Takt frei ist): Dateiwahl, dann die Frage S2 a mit demselben Merker
(WV2 a), danach ist der neue Clip markiert. Die Taktachse liest Wave-Dateien über einen Dekodierer, den das Panel
reicht (die Engine, wie sie beim Lesen ist), und merkt das Bild je Datei und Stand; ein Wave-Clip zeigt je
Wiederholung seine Welle, rechts die Marken ~ (*Follow tempo*) und ♪ (Autotune hat Abschnitte). Das Loop-Panel
öffnet für ein Wave-Muster den Wave editor (Edit base, Doppelklick, Sichttest-Aktion) und führt ihn wie die anderen
Editoren (Loop, Marke, Spitze, Hinweis, Bezugsclip). *Edit sample...* öffnet das Fenster *Record sample* im Editor
selbst (wie im Instrument-Creator, bis 30 s); speichert es, lädt der Klang neu, *Save as...* nennt die neue Datei,
vorn Weggeschnittenes rückt den Ausschnitt mit. Publish nennt die Datei als Sample und was die Herkunft nennt, und
schreibt beides beim Packen auf `user:<name>` um; die Datensicherung sichert ein eigenes Sample ohnehin im Bereich
Samples. Die Hüllen aus §4o tragen Wave-Muster seit 15b. Tests: `test_LoopWaveBarRuler` (vier Fälle: Modell,
Taktachse mit Menü, Panel mit Wave editor, Publish); `LUMIVIZ_WAVE_AXIS_IMAGE=<datei.png>` legt ein Bild ab.

**Wie 15k-1 gebaut ist (S169):** Die Engine bekommt `IAudioEngine::setRecordClock` und `recordClockMarks`: je
Aufnahmeblock eine Marke aus den bis dahin aufgenommenen Abtastwerten und der Uhr der Wiedergabe (Vorgabe: keine
Uhr, keine Marken; die BassEngine liest die Uhr im Aufnahme-Rückruf). `loop/RecordingClock` rechnet ohne Qt-Fenster:
`clockOffset` ist der Median aus Uhr minus Aufnahme, nur über Blöcke, an denen die Uhr lief (vor dem Start der
Wiedergabe steht sie still); `ClickProvider` spielt fünf Klicks, `measureLatency` findet sie in der Aufnahme wieder
(Ergebnis, gefunden / erwartet, Streuung; unter drei Klicks keine Messung); `cutTake` legt den Take an seine
Stelle in der Uhr, mit abgezogener Latenz, was vor der Aufnahme läge, bleibt still; `recordingVersion` gibt dem Loop
das Einzählen (reicht es vor Takt 0, rücken alle Clips nach hinten) und den Klick als eigenen Kanal (`kit:hat_closed`,
die Eins 1,0, sonst 0,6). Bei *Click only* endet der Loop am Aufnahmetakt (`cutFrom`: Clips ab dort
fallen weg, eine Wiederholung über die Grenze spielt eine auf die Takte davor gekürzte Kopie ihres Musters
`<Name> (count-in)` mit Effekten und Kurve des Clips, nicht eingefroren — von Claude gesetzt; die Kurve Expression
taugte dafür nicht, eingefrorene Clips und Saiten wenden sie anders an); der Klick reicht bis zum Ende des Takes,
bei „until Stop“ bis 600 s, damit der Spieler während des Takes nicht an den Anfang springt. Die Latenz wird je Paar aus Ein- und Ausgang gemerkt (QSettings `loop/latency/…`).
Das Fenster *Measure latency* (`loop/LatencyWindow`) misst über einen eigenen Mixer mit dem Klickgeber als Uhr,
*Use* merkt den Wert. Das Fenster *Record sample* hat einen Modus für Wave-Clips (`beginWaveClip`): der Hinweis
auf Kopfhörer, die Zeile Starts at bar / Count-in / Length / Play while recording (MH1 a, MH2 a, `Monitor`:
`LoopAndClick` 0, `ClickOnly` 1, `Free` 2, gemerkt unter `loop/recordPlayWhile`; frei: `startFree`/`stopFree`
wie beim Sample, die Aufnahme ist die Uhr — der Take von `m_freeFrom` (nach dem Einzählen) bis zum Ende des Takts
nach Stop über `cutTake`, `withoutSilenceHere` schneidet nur hinten, `takeBars` aus dem Ausschnitt aufgerundet) /
Latency mit *Measure latency...*, die Leuchte (LD1 a: `indicatorLightAt`, `SmoothClock`, `indicatorLightTick`) und der Streifen,
*Keep take* / *Discard*; der Loop spielt ab dem Einzähltakt, die Aufnahme beginnt, wenn er hörbar spielt, in der
Rate der Wiedergabe, höchstens 600 s; Stop rundet auf das Ende des Takts. Ein Take bleibt, wie er ankam — keine
Blende an den Enden, kein Normalize (von Claude gesetzt: Blenden und Gain trägt das Wave-Muster seit 15c, und
die Haken Trim silence und Normalize sind in diesem Modus nicht zu sehen). *Keep take* legt ihn als eigenes
Sample „Take n“ ab. Im Programm: `LoopPlayer::clock()`, in der Taktachse *Record wave clip...* (`waveRecordingRequested`),
im Wave editor *Record...* (`recordingRequested`), im Loop-Panel `recordWaveClip` — ein neuer Take legt einen
Wave-Clip am Starttakt an, *Record...* ersetzt die Datei des Musters (Ausschnitt und Lage auf 0). Tests:
`test_LoopRecordingClock` (sechs Fälle: Uhr, Latenz, Take, Fassung, `cutFrom`, Leuchte und `SmoothClock`; *Measure
latency* gegen ein ideales Gerät aus Pappe; der Take sitzt im Takt; Play while recording; frei aufgenommen mit
stillem Einzählen und Leuchte (MH2 a, LD1 a); das Panel),
`FakeRecording.hpp` mit Uhr und `block()`.

**Wie 15f gebaut ist (S169):** External `externals/signalsmith-stretch` — Signalsmith Stretch 1.4.0 (Commit `a670068`,
2026-09-25, MIT) mit den zwei Headern `stft.h` und `fft.h` aus Signalsmith Linear 0.6.4 (Commit `de55e6a`, MIT; die
Fassung, die Stretch 1.4.0 selbst verlangt), unverändert, Git-Blobs beim Laden geprüft, eigenes `Include.cmake`,
`README.md` mit Prüfsummen, Vermerk in `THIRD_PARTY_NOTICES.md`; gebunden an `LumiViz.Core`. Die Schnittstelle
`loop/TimeStretcher` (`compute(stereo, rate, outFrames, halbtoene)`, `timeStretcherImplementations()`, `timeStretcher()`): Stereo hinein,
Stereo in der verlangten Länge heraus, die Tonhöhe je Block nach einer Kurve; kein Typ von Signalsmith geht nach
außen. Die Umsetzung rechnet ein Stück fester Länge wie im README der Bibliothek (`seek` mit `inputLatency()`,
`process` je Block, `inputLatency()` Stille, `flush`, Vorlauf ab). `std::mt19937` mit festem Samen statt
`std::default_random_engine`: diese ist je Standardbibliothek eine andere Maschine. Die Spur **Pitch** wirkt:
`WaveSound::pitch` (Punkte in ms ab dem Musteranfang, Halbtöne), im Namen je Punkt `;<ms>:<ht>` vor dem `|` —
**nur, wenn ein Punkt die Tonhöhe ändert**, sonst derselbe Name wie seit 15c (Freeze-Abdrücke und Loop Werte
bleiben); `computeWave` schickt das hörbare Stück vor Gain und Blenden durch `timeStretcher()`, gleich lang. Der Wave
editor hat unter Expression die Spur **Pitch** (Undo „Change pitch“). Von Claude gesetzt: 256 Abtastwerte je Block
(`kTimeStretcherBlock`), der Samen, die Spur Pitch zeigt ±12 Halbtöne (`kPitchRange`, Werte bis ±24 bleiben, gekappt
gezeichnet) und rastet auf ganze Halbtöne, mit Shift auf Hundertstel; *Voice* rechnete bis zum eigenen PSOLA (15h)
wie *General* (seit 15h mit PSOLA). Gemessen (Release-clang): 10 s Stereo mit +3 Halbtönen in rund 0,1 s, 1 % der Echtzeit. Tests:
`test_LoopTimeStretcher` (sechs Fälle je Umsetzung: Tonhöhe ±12/+7/0 an einem Sinus auf 0,5 %, Dauer doppelt und halb,
Kurve je Block, zweimal Bit für Bit gleich, kurze und leere Klänge, Bezugswerte `werte/dehner_bezug.txt` gegen
beide Compiler — neu mit `LUMIVIZ_TIME_STRETCHER_REFERENCE_WRITE=1` —, Rechenzeit); in `test_LoopWaveSound` „15f: die Spur
Pitch“, in `test_LoopWaveEditor` die Spur Pitch über die Fläche.

**Wie 15g gebaut ist (S169):** `loop/PYin` — neben `loop/Grundton` (das für *Detect* bleibt), eigener Nachbau nach Mauch & Dixon 2014 (Herleitung, Druckfehler „α = 1“
im Paper und was offenbleibt: `docs/modellierung/wave-clips/recherche/2026-11-01_S169_pyin.md`): Stufe 1 mit 100
Schwellen und Beta(2, β), p_a = 0,01, d über die Autokorrelation mit `loop/Fft`; Stufe 2 mit 480 Stufen zu 10 Cent
(55 … 880 Hz), gesungen / nicht gesungen 0,99 / 0,01, Sprung höchstens 25 Stufen, Viterbi. Rahmen 2048, Schritt 256 bei
44,1 kHz, bei anderer Rate dieselben Zeiten; Rahmen k beginnt W/2 vor k · Schritt (von Claude gesetzt, an vocadito
gegengeprüft). Ausgabe `PitchContour` (je Rahmen hz, 0 = nicht gesungen, und die Summe der Kandidaten).
`loop/PitchCache` merkt je Datei (WV8 a): Abdruck = SHA-1 über `kPitchVersion` und den Inhalt, im
Arbeitsspeicher und als `pitch/<abdruck>.lvpitch` neben `frozen` (nicht in der Datensicherung). Gemessen an vocadito
(Bericht `docs/modellierung/wave-clips/proben/S169_pyin_vocadito.md`): mit dem Mittelwert 0,10 / 0,15 / 0,20 RPA 50 Cent
86,3 / 91,6 / 93,9 %, Fehlalarm 4,8 / 7,5 / 9,7 %, Oktavfehler 0,21 / 0,27 / 0,49 %, F 91,4 / 93,7 / 94,2 %; der
Zeitbezug trifft (Gipfel bei 0 Rahmen). Rechenzeit unter Release-clang 2,2 % der Echtzeit. Vorgabe des Mittelwerts
**0,20** (PY1 a). Tests: `test_LoopPYin` (Kandidaten, gehaltener Ton zwischen Stille, Gleiten über eine Oktave und
Vibrato ±50 Cent auf wenige Cent, schwacher Grundton ohne Oktavfehler, 48 kHz und zweimal gleich, der Speicher,
Rechenzeit; Messfall `LUMIVIZ_VOCADITO=<Folder>`).

**GA1 a — Messfall an Vocadito (Patrik S169):** der Messfall von 15g misst pYIN an **vocadito** (Bittner, Pasalo,
Bosch, Meseguer Brocal, Rubinstein 2021; Zenodo 5578807, CC BY 4.0): 40 Ausschnitte einstimmigen Gesangs, mono 16 bit
44,1 kHz, zusammen 817 s, mit beschrifteter Tonhöhe je 5,8 ms — gemessen werden der Anteil der Frames innerhalb 50 Cent,
die Erkennung gesungen / nicht gesungen und Oktavfehler je Ausschnitt, mit `LUMIVIZ_VOCADITO=<Folder>`; der Bericht
unter `docs/modellierung/wave-clips/proben/`. Gleiten und Vibrato belegen zusätzlich gerechnete Töne mit bekanntem
Verlauf; eine eigene Aufnahme Patriks ist jederzeit Hörprobe, kein Prüfmaß. Nachgesehen: in allen 40 Ausschnitten
Gleiten (über 150 Cent in 50 ms), Schwanken über 20 Cent in 5–79 % der 200-ms-Fenster — die Kippbedingung (zu grob,
zu wenig Bewegung) trifft nicht zu. Verworfen b (eigene Aufnahme ohne beschriftete Tonhöhe: nur Plausibilität).
**Ablage** (Vorgabe Patrik, wie InstrumentsCalculation): `…\cmake\samples\Gesang\Vocadito_Zenodo5578807\`, im Repo
`HERKUNFT.md`, `SHA256SUMS`, `LADELISTE.tsv` unter `docs/modellierung/wave-clips/daten/Vocadito_Zenodo5578807/`; nicht
mehr Gebrauchtes archiviert Patrik auf die externe Platte.
- **PY1 a — Vorgabe der Schwellenverteilung von pYIN (Patrik S169):** Mittelwert **0,20** statt der zuerst gesetzten
  0,10. An vocadito (92 966 gesungene, 47 816 stumme Rahmen) mit 0,10 / 0,15 / 0,20: übersehen 13,4 / 7,7 / 5,0 %,
  Fehlalarm 4,8 / 7,5 / 9,7 %, Oktavfehler 0,21 / 0,27 / 0,49 %, F 91,4 / 93,7 / 94,2 % — mit 0,20 rund 9 200 falsche
  Rahmen statt 14 800; ein übersehener Rahmen bliebe in Autotune unkorrigiert. Das Paper bevorzugt an synthetischem
  Gesang knapp 0,10 (F 98,7 / 98,6 / 98,4 %). Verworfen b (0,10), c (0,15). Kippt, wenn der Prüfstein 15h oder die
  Hörproben zu Autotune (15i) zeigen, dass Fehlalarme hörbar stören (etwa falsche kurze Noten bei *Detect notes* in
  Pausen).

**Wie 15h gebaut ist (S170):** `loop/Psola` — TD-PSOLA nach Moulines & Charpentier 1990 als zweite Umsetzung von
`TimeStretcher` (`timeStretcherImplementations()`, `timeStretcherForVoice()`; *Voice*). Marken je Periode aus pYIN auf dem Klang selbst, am
Gipfel des bei 1 kHz geglätteten Mono-Signals (±20 % um die erwartete Stelle), parabolisch auf einen Bruchteil
verfeinert; in stummen Stellen alle 5 ms, dort bleibt die Tonhöhe. Körner von Nachbarmarke zu Nachbarmarke (Hann je
Hälfte), gesetzt im Abstand Periode / β auf Bruchteile, gelesen mit gefenstertem Sinc (16 Stützen, Kaiser β = 8, 1024
Phasen); bei Überlagerung geteilt durch die Summe der Fenster, bei β < 1 je Korn √(1/β). Ohne Änderung ergibt PSOLA
den Klang wieder (auf 10⁻⁶). Im Wave-Muster: `WaveSound::stimme` bei *Voice* und Spur Pitch, im Namen `;voice` — ohne
Spur derselbe Name wie bisher. `TimeStretcher::keepsFormants()`; der Tonhöhenfall an einem Sinus gilt nur für Umsetzungen
ohne Formanterhalt, an einem Klang mit Obertönen (gemessen mit pYIN) für jede. Von Claude gesetzt: 1 kHz, ±20 %,
5 ms, das Sinc, √(1/β), die Begrenzung auf ±36 Halbtöne. Tests: `test_LoopTimeStretcherBenchmark` (Marken und Wiedergabe
ohne Änderung; PSOLA an zwei Stimmen ±5 auf 5 Cent, Hülle unter 3 dB, Pegel ±3 dB, Signalsmith als Gegenprobe; der
volle Prüfstein mit `LUMIVIZ_TOUCHSTONE_15H=<Folder>`), Bezugswerte `werte/dehner_bezug_td-psola.txt` unter beiden
Compilern; in `test_LoopTimeStretcher` „15h Tonhoehe“. Gemessen (Release-clang): 10 s Stereo +3 in 315 ms, 3,2 % der
Echtzeit.

**Prüfstein 15h (S170)** — Bericht `docs/modellierung/wave-clips/proben/S170_pruefstein_15h.md`, Hörproben lokal unter
`.claude/handover/hoerproben_15h/`: acht gerechnete Stimmen (Formanten nach Peterson & Barney 1952), ±3 / ±7 / ±12
Halbtöne. Im Mittel Hüllenfehler PSOLA 2,1 dB, Signalsmith 12,7 dB, Signalsmith mit Formanterhalt 6,1 dB; F1 5,6 /
31,4 / 10,2 %; Zieltonhöhe im Median 0,7 / 1,1 / 1,1 Cent; Nebengeräusch über dem Klang 0,8 / 18,1 / 23,4 dB.
**Urteil nach WV6 a: PSOLA hat einen klaren Vorteil, *Voice* bleibt** (keine neue Frage). Signalsmith mit
Formanterhalt war Gegenkandidat und geht nicht ins Programm (`timeStretcherSignalsmithFormants()` nur für den Prüfstein).
Befunde: (1) pYIN verlor hohe Stimmen (Sopran bei 440 Hz zu 0 % gesungen, die halbe Periode liegt über dem HMM) —
PY2 a; (2) der Pegel folgt den Formanten (bis −18 dB bei /i/ 392 Hz +12, gegen die Hülle nur ±4 dB) — beobachten
in den Hörproben zu 15i.

- **PY2 a — Talregel in Stufe 1 von pYIN (Patrik S170):** je Schwelle das erste **Tal** von d′ unter der Schwelle mit
  einer Periode im Bereich des HMM (55 Hz bis zur obersten Stufe, 875 Hz), wie librosa `pyin`; ohne eines das tiefste
  Tal im Bereich mit p_a. Statt der ersten Stelle ab τ = 2 wie im Paper: dort wählte YIN bei hohen Stimmen die halbe
  Periode (Sopran 440 Hz: 889 Hz, d′ 0,058 gegen 0,0001 bei der vollen), sie lag über dem HMM, der Rahmen galt als
  stumm. Gemessen: Sopran 0 → 99,6 % gesungen, PSOLA dort ±3 von 86,5 / 100 auf 2,3 / 1,1 Cent; die sieben anderen
  Stimmen gleich; vocadito (Mittel 0,20) RPA 50 93,90 → 93,97 %, F 94,16 → 94,18 %, Oktave 0,491 → 0,495 %
  (`proben/S170_pyin_vocadito.md`). `kPitchVersion` 2 — gemerkte Verläufe werden neu gemessen. Verworfen b (wie
  im Paper). Kippt, wenn eine beschriftete Aufnahme hoher Stimmen mit der Talregel mehr Oktavfehler zeigt; vocadito
  reicht im Mittel nur bis rund 349 Hz.

**Wie 15i gebaut ist (S170):** `loop/Autotune` (ohne Qt) rechnet die Korrektur je Rahmen des Tonhöhenverlaufs:
im Abschnitt Strength · (Zielton − gesungener Ton) in Halbtönen, ein stummer Rahmen hält den letzten Wert, außerhalb
0; der Wert folgt mit einem Pol, τ = Speed / 3 (nach *Speed* 95 % des Wegs; Speed 0 springt), und klingt nach einem
Abschnitt mit dessen Speed aus. *Detect notes* (`detectNotes`): je gesungenem Rahmen der nächste Ton der Tonart (Dur,
natürliches Moll, chromatisch), ein Ton bleibt, bis ein anderer um mehr als 0,3 Halbtöne näher liegt; stumme Lücken bis
60 ms gehören zur Note, Noten unter 80 ms fallen weg; dazu „eine Stimme“ (mindestens 30 % gesungen, Summe der
Kandidaten im Median ≥ 0,6). Im Klang: `WaveSound::autotune` (nur Abschnitte mit Strength über 0), im Namen je
Abschnitt `;at:<anfang>:<ende>:<ton>:<cent>:<strength>:<speed>` — ohne Abschnitte derselbe Name wie bisher;
`computeWave` nimmt den Verlauf und addiert die Korrektur zur Spur Pitch, der Tonauftrag holt ihn mit
`pitchContourOf` (je Inhalt gemerkt, „Pitch not measured, Autotune off“ im Bericht, wenn es nicht geht). Wave
editor: die Spur Autotune 120 px hoch, mindestens 12 Halbtöne, die gesungene Tonhöhe gestrichelt, die korrigierte
orange, die Zielnoten als Kästen mit Name über dem Kasten; der Editor misst im Hintergrund (`waitForPitch`). Gesten:
Klick wählt, Ziehen verschiebt in Zeit und Halbtönen (Shift: Cent), Kanten kürzen, Aufziehen auf freier Fläche legt
an, Ctrl+Klick teilt, Doppelklick oder Entf löscht; Menü *Split here*, *Join with next*, *Delete note*, *Clear notes*.
Zeile darunter: Key, Scale, *Detect notes*, Strength, Speed (der gewählten Note, sonst die Vorgabe am Muster),
*Selected section only*; findet *Detect notes* eine Stimme, während *General* gilt, steht „One voice found“ mit *Use
Voice* da (WV6 a). **Ohne Gesang** (nach Patriks erstem Versuch im Programm: eine Beatbox-Aufnahme, pYIN fand 0 von
449 Rahmen gesungen, die gezogenen Zielnoten taten nichts): findet der Verlauf im Ausschnitt keinen gesungenen Rahmen,
stehen in Spur und Zeile „No sung pitch in this section — Autotune needs a single sung voice (not beatbox or
speech)“; findet *Detect notes* nichts, ersetzt es nichts und sagt „No notes found — nothing sung in this section“
(bzw. „… the sung parts are too short“). Die Marke ♪ in der Taktachse gibt es seit 15e. Von Claude gesetzt: τ = Speed / 3, Hysterese 0,3,
Lücke 60 ms, kürzeste Note 80 ms, die Schwellen für „eine Stimme“, die Höhe der Spur, kürzeste gezogene Note 20 ms,
Messrate des Editors 44,1 kHz. Tests: `test_LoopAutotune` (Korrektur, *Detect notes*, Bearbeiten, Name, gerechnet mit
*General* und *Voice* auf 3 Cent, Tonauftrag), in `test_LoopWaveEditor` „15i: die Spur Autotune“
(`LUMIVIZ_WAVE_AUTOTUNE_IMAGE`); Tests mit Wave editor legen den Speicher der Verläufe in einen Wegwerf-Ordner
(`PitchFolder.hpp`).

**Wie 15j gebaut ist (S170):** `waveTempoFactor` (in `WavePattern`) ist die eine Stelle für den Faktor: mit *Follow
tempo* Tempo des Loops durch Bezugstempo, sonst genau 1. Abtastwert k des Musters liegt bei start · rate + (k − v) · r
in der Datei (v = die Lage in Abtastwerten — sie bleibt in Schritten), hörbar von max(0, v) bis v + (Ende − start ·
rate) / r; das Stück geht durch den Dehner (*General* Signalsmith, *Voice* PSOLA), die Tonhöhe bleibt, Spur Pitch und
Autotune wirken mit (Autotune an der Sekunde der Datei). Im Namen `;tempo:<faktor>` — ohne *Follow tempo* oder mit
Faktor 1 derselbe Name wie bisher, Bit für Bit derselbe Klang; ein Tempowechsel des Loops gibt einen neuen Klang (und
Freeze-Abdruck). `waveNeededSeconds` dekodiert entsprechend mehr. Taktachse und Wave editor zeichnen die Welle
gedehnt; Griffe, Zielnoten und das Ziehen rechnen mit „Sekunden der Datei je Schritt“. Im Wave editor ist *Follow
tempo* hell (Undo „Follow tempo“ / „Play as recorded“). Tests: `test_LoopFollowsTempo` (Faktor und Name, Faktor 1 Bit
für Bit, Faktor 2 und 0,5 mit *General* und *Voice* — Ton an der richtigen Stelle, Tonhöhe auf 5 Cent —, Lage und
Auftakt, Bedarf), in `test_LoopWaveEditor` „15j: Follow tempo“.

**Wie 15k-2 gebaut ist (S170):** `loop/Bounce` (ohne Datei und Ton) ändert und prüft den Loop: `bounceBars` (Clip
plus Nachklang, aufgerundet, mindestens der Clip, höchstens bis zum Anfang des nächsten Clips im Kanal), `insertBounce`
(neues Wave-Muster „<Muster> bounce“, frei gemacht, Bezugstempo = Tempo des Loops, *Follow tempo* aus, Fade out
`kBounceFadeMs` = 20 ms, wenn der Nachklang am nächsten Clip endet; Herkunft `clipFile`; der Clip an seinem Ort mit
einer Wiederholung, ohne Effekte und Expression; das ursprüngliche Muster bleibt), `sourceChanged` (das gleichnamige
Muster weicht von der Herkunft ab oder fehlt), `restoreSource` (der Ursprungsclip mit Wiederholungen, Effekten,
Expression und dem **jetzigen** Muster — fehlt es, aus der Herkunft; passt er nicht mehr, nichts; das Wave-Muster
bleibt), `renewBounce`. `loop/BounceJob` rechnet auf einem Thread wie ein Clip in `FreezeJob` (Töne, dann
`computeClip`, F3 a). Das Loop-Panel (`bounce`, `bounceAgain`, `restoreSourceOf`, `waitForBounce`) legt die Datei als
eigenes Sample ab („<Muster> bounce“, sonst „… 2“ — nie über ein vorhandenes, damit Undo die alte Datei wieder trifft)
und ändert den Loop als einen Undo-Schritt („Bounce to wave clip“, „Bounce again“, „Revert to source“); hat sich der
Clip während des Rechnens geändert, ersetzt es nichts und sagt es im Bericht. Hinweiszeile „Bouncing … n %“.
Taktachse: im Menü eines Drum- oder Instrument-Clips hinter *Freeze clip* **Bounce to wave clip**, an einem Wave-Clip
mit Herkunft **Bounce again** und **Revert to source**; die Marke **source changed**. Von Claude gesetzt: der Name
„<Muster> bounce“, die Blende 20 ms, ein neues Sample je Bounce. Tests: `test_LoopBounce` (ohne Fenster und über das
Panel mit Menü, Rechnung, Sample im Wegwerf-Ordner, Undo, *source changed*, *Bounce again*, *Revert to source*).

- **BC1 a — Nachklang beim Bounce wie Freeze und Export (Patrik S170):** WV7 a nannte „Nachklang bis −60 dB“ und
  zugleich „rechnet wie *Export audio…* und Freeze“ — die rechnen bis unter −96 dB (`kTailSilenceDb`, WX4 a).
  Berichtigt: eine Rechnung für Freeze, Export und Bounce. Gemessen (Klavier-Clip 4 s, Hall 1,8 s): Datei 5,55 s, über
  −60 dBFS bis 4,57 s — beide Grenzen 3 Takte. Verworfen b (Schnitt bei −60 dB nur für Bounce). Kippt, wenn lange
  Hallfahnen regelmäßig ganze Takte beinahe Stille anhängen.

**Wie 15l gebaut ist (S171):** Modell (`Loop.hpp`): `Channel::id` (ST2 a, ab 1; `sanitize` gibt einer fehlenden oder
doppelten — die erste von zweien bleibt — die nächste freie, `freeId`: über jeder Kennung eines Kanals **und**
jeder, die ein Baustein nennt, damit ein neuer Kanal nicht still an den Verweis auf einen gelöschten anschließt) und
der fünfte Baustein `ClipSidechain` (ST1 a: `channel` = Kennung, `depthDb` 0 … 48, `attackMs` 0,1 … 100, `releaseMs`
10 … 2000; Vorgabe 12 dB, 5 ms, 150 ms). `controlChannel` löst die Kennung auf und erkennt den **Kreis** über jeden
Baustein, ob an oder aus (so kippt er nicht mit einem Schalter); `controlSources` sammelt, was ein Clip mittelbar
braucht. `sanitize` meldet „Sidechain in a loop: …“ und „Sidechain channel not found: …“; der Verweis bleibt stehen.
Datei: `.lvloop` **Fassung 17** — `id` je Kanal, `type: "sidechain"` mit `channel`, `depth`, `attack`, `release`.
Rechnen: `plane` legt je genanntem Kanal einen `Tap` an (ausgehend von den eingeschalteten Kanälen, auch
mittelbar, in der Folge, in der sie zu rechnen sind); ein genannter Kanal wird auch ausgeschaltet geplant, seine
Schläge tragen weder Fader noch Loop (`Tap::factor` trägt beides, 0 = aus). Der Klangerzeuger rechnet je Block
zuerst die Abgriffe (ihre Busse in den Abgriff, dann mal Faktor in die Summe), danach die übrigen Busse wie bisher;
jeder Baustein bekommt den Block seines Abgriffs (`ClipEffectChain::compute(…, controller)`). Ein Bus mit Steuersignal gilt nie
als verklungen (seine Hülle folgt dem Signal weiter). Ohne wirksamen Sidechain rechnet alles Bit für Bit wie bis 15k
(Loop Werte, Klangfassung unverändert). `SidechainEffect`: Hülle der Spitze beider Seiten (Tiefpässe erster Ordnung,
Attack beim Steigen, Release beim Fallen), höchstens 1; Faktor exp(−ln 10 / 20 · Tiefe · Hülle). Freeze: `clipVersion`
nimmt die genannten Kanäle ausgeschaltet und ohne Fader mit, an ihrer Stelle; `fingerprintVersion` lässt einen gesteuerten
Clip an seinem Takt (wo er zu den genannten Kanälen liegt, klingt) und macht Namen und Kennungen fest (eigener Kanal 1, genannte 2 …).
Austausch: `insertInto` gibt dem Kanal der Datei eine neue Kennung (oder die des Kanals, in den der Clip kommt), ein
Verweis darauf folgt; ein Verweis aus der Datei hinaus wird keiner (`Insertion::withoutControlSignal`, Meldung in der
Taktachse) — die Kennung eines anderen Loops träfe sonst einen beliebigen Kanal. Fenster *Clip effects*: *+ Add* →
**Sidechain**, Seite mit **Channel** (None und jeder Kanal außer dem eigenen; eine fehlende Kennung bleibt sichtbar),
**Depth**, **Attack**, **Release**, Hinweis bei Kreis oder fehlendem Kanal; der Kasten zeigt „Kick · −12 dB“. Von
Claude gesetzt: die Grenzen und Vorgaben, die Formel der Hülle, ein Abgriff nach den Effekten der Clips (Insert vor dem
Fader), *Play pattern* im Editor (`soloVersion`) spielt ohne Steuersignal. Tests: `test_LoopControlSignal` (Kennung und
Datei, Kreis, Klangerzeuger gegen die Hülle von Hand, Freeze und Abdruck, Austausch, Fenster; Bild mit
`LUMIVIZ_SIDECHAIN_IMAGE`).

**Wie 15m abgeschlossen ist (S171):** Benutzerhandbuch 1.206.0 — §16 neu „Tondateien im Loop: Wave-Clips“
(Anlegen, Wave editor, Autotune, *Record wave clip*, Bounce, was mitgeht), „Effekte am Clip“ mit Sidechain, „Clips
und Kanäle“ mit den neuen Einträgen, „Eine Loop-Datei von Hand“ mit `wave`, `id`, `sidechain`; §17 `.wav` als
Tondatei eines Wave-Clips. Sichttest-Liste `.claude/handover/Sichttest_WaveClips.md` (W, E, T, A, R, B, S, X, Urteile
U1–U4). Beim Abgleich der Texte gefunden und behoben: die Zeilen von Bounce (`bounceReport`, etwa „The clip changed
while bouncing — nothing was replaced“) kamen nie in die Berichtzeile des Panels, obwohl 15k-2 es vorsah — jetzt
schon, belegt in `test_LoopBounce`.

**Vorgabe Patrik (S169) zu 15k:** die Aufnahme berücksichtigt einen **später folgenden Live-Loop-Modus**. Heute nimmt
die Engine ohne Bezug zur Wiedergabe auf (`IAudioEngine::recordStart` … `recordStop`, Stufe 11b: ein Puffer, keine
Stelle im Loop, keine Latenz). Ein Live-Loop-Modus braucht Aufnahmen, die zur laufenden Wiedergabe gehören.

- **WV10 a — Zielbild des Live-Loop-Modus (Patrik S169):** er nimmt auf, während der Loop läuft; Start und Stopp auf
  einer Taktgrenze, auf Wunsch mit Einzählen; das Aufgenommene spielt ab der nächsten Wiederholung mit; weitere
  Durchgänge legen sich als Schichten darüber (Overdub). Aufgenommen wird **Ton in Wave-Clips und live gespielte Noten
  in Instrument- und Drum-Muster** (Tastatur des Rechners oder MIDI-Gerät); beide nehmen ihre Stelle im Loop aus
  derselben Uhr und ziehen die gemessene Latenz ab. Verworfen b (nur Ton): ließe den Weg zu live gespielten Noten
  liegen, für den L1 a den Rechenkern gewählt hat. Der Modus selbst ist eine eigene Stufe nach 15.
- **WV10-1 a — 15k baut die gemeinsame Grundlage (Patrik S169):** (1) eine **Aufnahme an der Wiedergabe** — die
  Engine nennt zum ersten aufgenommenen Abtastwert die Stelle in der Uhr der Wiedergabe; die Schnittstelle hängt
  nicht an Wave-Clips, Noten nutzen sie später; (2) die **Latenz gemessen**: *Measure latency* gibt einen Klick aus
  und findet ihn am Eingang wieder, gemerkt je Paar aus Ein- und Ausgang, von Hand korrigierbar, abgezogen; (3)
  *Record wave clip...* nimmt bei **laufendem Loop** auf, Start und Stopp auf einer Taktgrenze, auf Wunsch mit
  Einzählen. Overdub, das Mitspielen ab der nächsten Wiederholung und die Noten gehören zur Stufe des
  Live-Loop-Modus. 15k wächst, die Nummern 15b–15m bleiben; vor 15k eine Skizze für *Measure latency* und das
  Einzählen. Stand der Messung bei der Wahl: Ausgabe 25 ms (BASS, `BASS_DEVICE_LATENCY`, Log der Release-clang-App
  31.10.), der Mixer ohne eigenen Puffer (`BASS_ATTRIB_BUFFER` 0); der Eingang nicht gemessen. Bei 120 BPM ist ein
  Sechzehntel 125 ms (gerechnet). Verworfen b (nur ein leeres Feld in der Schnittstelle): *Record wave clip...* läge
  schon in 15k neben dem Takt, der Live-Loop-Modus müsste die Aufnahme im Kern ersetzen.
- **WR1 a — Aufnahme vorgezogen (Patrik S169):** 15k wird geteilt. **15k-1 Aufnahme** (WV10-1 a: die Aufnahme an der
  Wiedergabe, *Measure latency*, *Record wave clip...* und *Record...* im Wave editor) kommt vor 15f; **15k-2 Bounce**
  (WV7 a) bleibt an der Stelle von 15k, nach 15j. Reihenfolge: 15k-1, 15f, 15g, 15h, 15i, 15j, 15k-2, 15l, 15m. Grund:
  mit der Aufnahme im Programm entsteht die Aufnahme echten Gesangs für den Messfall vor 15g selbst; Bounce schaltet
  nichts frei. Verworfen b (15k ganz vorziehen).
- **SK15k-1 a — Skizze der Aufnahme gebilligt (Patrik S169):** (A) ein Modus des Fensters *Record sample* für
  Wave-Clips — Input mit Pegel; **Starts at bar** (der angeklickte Takt), **Count-in** (keins, 1 oder 2 Takte, Vorgabe
  1), **Length** („until Stop“ oder eine feste Zahl Takte), **Click while recording** (Vorgabe an); **Latency** (der
  gemerkte Wert je Paar aus Ein- und Ausgang, von Hand änderbar) mit **Measure latency...**; ein Streifen mit Einzählen,
  Aufnahme und Ende; **Record**, **Stop** (rundet auf das Ende des Takts), **Keep take** (legt die Aufnahme als eigenes
  Sample ab und setzt den Wave-Clip an den Starttakt, mit abgezogener Latenz), **Discard**. Der Loop spielt ab dem
  Einzähltakt, die Aufnahme beginnt genau an der Taktgrenze. (B) das kleine Fenster **Measure latency**: fünf Klicks
  ausgeben und am Eingang wiederfinden, Ergebnis mit Streuung, **Use**. Gezeichnet mit dem Zeichenwerkzeug in S169.
- **MH1 a — Play while recording (Patrik S169, nach dem ersten Versuch im Programm):** Befund: ohne Kopfhörer nahm
  das eingebaute Mikrofon (Realtek Microphone Array, der einzige aktive Eingang) den Loop aus den Lautsprechern mit
  auf — der Aufnahmeweg war richtig. Statt des Hakens *Click while recording* eine Auswahl **Play while recording**:
  *Loop and click* (Vorgabe, wie bisher), *Click only*, *Nothing* (der Loop spielt nur das Einzählen, während des
  Takes ist es still, die Takte zeigt der Streifen); gemerkt. Unter dem Eingang der Hinweis „Without headphones the
  microphone hears the speakers — use headphones, or play only the click or nothing.“ Die Datei ändert sich nicht.
  Verworfen b (nur der Hinweis: ohne Kopfhörer bliebe der Loop im Take), c (der Loop spielt nie mit: nähme das
  Mitspielen mit Kopfhörern weg). Die Stufe „nur der Loop, ohne Klick“ des alten Hakens entfällt damit.
- **MH2 a — frei aufnehmen als Vorgabe (Patrik S169, nach dem zweiten Versuch):** Auch *Nothing* zählte ein und
  wartete auf die Wiedergabe; im Instrument-Editor nimmt *Record sample* einfach auf. Mitspielen braucht es nur mit
  Kopfhörern, eigentlich erst im Live-Loop-Modus. Jetzt: **Nothing — record right away** (Vorgabe) nimmt auf wie ein
  Sample — Record startet sofort, nichts spielt, kein Einzählen, bis 600 s, mit *Trim silence at both ends* und
  *Normalize level*; *Keep take* legt den Take an *Starts at bar*, aufgerundet auf ganze Takte; Count-in, Length und
  Latency sind ausgegraut. *Click only* und *Loop and click* bleiben für Kopfhörer (Take genau im Takt, Latenz
  abgezogen). Das *Nothing* aus MH1 a (einzählen, dann still) entfällt. Verworfen b (immer frei, Mitspielen erst mit
  dem Live-Loop-Modus). Dazu Patrik: eine Leuchte, die je Takt aufleuchtet (LD1).
- **LD1 a — Leuchte je Schlag, stilles Einzählen (Patrik S169):** Startzeit und Tempo sind bekannt — die Aufnahme
  zählt ihre Abtastwerte selbst. Eine Leuchte neben dem Streifen, auf jedem Schlag kurz an, auf der Eins hell, in
  allen drei Stufen. Bei *Nothing* sind Count-in und Length wieder wählbar: Record startet sofort, die Leuchte zählt
  still ein, der Take beginnt genau auf der Eins von *Starts at bar*; Stop nimmt bis zum Ende des Takts weiter auf;
  *Trim silence* schneidet nur hinten (vorn geschnitten rückte jeder Einsatz auf die Eins — bei 120 BPM 4/4 bis
  1,5 s daneben, gerechnet). Verworfen b (Leuchte nur je Takt als Hinweis, Trim an beiden Enden). Von Claude gesetzt:
  120 ms je Schlag, Farben, ein eigener Zeitgeber von 10 ms, die Uhr zwischen den Blöcken fortgeschrieben
  (`SmoothClock`, höchstens 50 ms voraus). **Nicht ausgeglichen:** die Leuchte zeigt den Stand der Aufnahme, der um die
  Eingangslatenz spät ist — um so viel liegt ein Einsatz auf die Leuchte im Take spät; gemessen ist nur Hin- und
  Rückweg zusammen.

### Abgleich mit den Quellen (S168)

| Quelle | Wo im Plan |
|---|---|
| Q1 Autotune als Effekt am Clip, Messung mit *Detect* geteilt | WV9 a (als Spur statt Baustein, begründet); Messung: 15g baut pYIN auf `loop/Grundton` |
| Q2 Audio-Clip als dritte Art mit Autotune-Spur; Ort, Datei, Bearbeitung offen | 15b–15e (WV2 a Datei, WV3 a Bearbeitung, SK15-1 a Ort), 15i (Spur) |
| Q3 nach Freeze; *Bounce* (F1 c) | 15c nutzt den Weg von Freeze (Wellenform im Rechenkern), 15k *Bounce* (WV7 a) |
| Q4 Stufentabelle Zeile 15 | die Zeile nennt §4p; Stand nachgeführt |
| Q5 `loop/Grundton`, an echten Aufnahmen nie geprüft | 15g (Messfall an echtem Gesang) |
| Q6 Wave-Muster in derselben Hülle, ohne neue Fassung | 15b, 15e |
| Q7 F1 a–F5 a: Abdruck, Ordner `frozen`, Publish | 15c (Freeze eines Wave-Clips), „Klänge“ oben (Abdruck), 15e (Publish) |
| Q8 *Export audio...* mit derselben Rechnung | 15c |
| Q9 SF3 a, SF5 d: Spur Pitch, Expression am Clip | 15d (Expression), 15f (Pitch); Sustain, Sostenuto, Vibrato von Claude weggelassen, nicht entschieden (ein Wave-Muster hat keine Noten zum Halten; Vibrato ginge über die Spur Pitch) |
| Q10 Talkbox braucht Wave-Clips | 15l (Steuersignal, WV5 a); die Talkbox selbst danach als eigene Stufe |

**Wie 15a gebaut ist (S168):** `Pattern::swingOffset` (−1 … 1 wie `Loop::swing`), `swingOf(loop, muster)` —
ohne Offset genau `loop.swing`, sonst Summe auf 0 … 1; `sanitize` begrenzt; `.lvloop` **Fassung 15** mit
`swingOffset` an jedem Muster, immer geschrieben (fehlt es: 0). `plane` (Rechenkern) und `tonesInChannel` /
`setChain` (Saitenplan) nehmen den Swing des Musters statt des Loops. `setSwingOffset` in `Editing`. Das
Bauteil `loop/GridRow` (Objektnamen `<id>Grid`, `<id>SwingOffset`, `<id>SwingPlays`) steht in
Drum- (`drum`) und Instrument-Editor (`instrument`); die Felder `drumBeats`, `drumStepsPerBeat`, `drumSwing` und
`DrumEditor::setGrid`/`setSwing` sind fort — dafür im Panel `loopBeats`, `loopStepsPerBeat`, `loopSwing`,
`LoopPanel::setGrid`/`setSwing` (Undo „Change grid“, „Change swing“), in den Editoren
`setSwingOffset` (Undo „Change swing offset“). Der Freeze-Abdruck geht über `asJson` mit `version`: mit
Fassung 15 bekommt jeder Clip einen neuen Abdruck und wird beim nächsten Speichern neu eingefroren, wie bei
Fassung 14. Tests: `test_LoopSwingOffset` (drei Fälle), `test_LoopDrumEditor` angepasst, die Fassungs-Literale
in zwölf Prüfungen auf 15.

## 4q. Spuren und Tempo (Skizze gebilligt, Patrik S265, SK-T1 a; Spuren im Editor gebaut, SPT-2; Tempo-Zeile gebaut, SPT-5)

Grundlage: TP1 a, SV1 a, SV2 a, SV3 a (`Spielweisen_Konzept.md`, Teilplan „Spuren und Tempo“). Die Skizze zeigte
oben das Loop-Panel mit der Tempo-Zeile, unten zwei Spuren des Instrument-Editors (*Expression*, *Sustain*).

**Die Tempo-Zeile im Loop-Panel:**

- **Ort:** eine eigene Zeile **Tempo** direkt unter dem Lineal, über allen Kanälen, so breit wie die Achse; sie
  rollt und zoomt mit ihr. Sie gilt für den ganzen Loop, alle Kanäle (TP1 a). Im Kopf (150 px) stehen „Tempo“, der
  Wertebereich der Zeile (in der Skizze „40 – 160 BPM“) und „♩ = 72 aus BPM“.
- **Vorgabe:** bis zum ersten Punkt gilt das Feld **BPM** der Abspiel-Zeile; die Zeile zeigt es grau gestrichelt auf
  seiner Höhe, beschriftet „72 (BPM)“. Ohne Punkte spielt der Loop wie heute.
- **Punkte:** violett, durch eine Linie verbunden (Rampe); zwei Punkte an derselben Stelle sind ein **Sprung**,
  gezeichnet als senkrechter Strich mit zwei Griffen (in der Skizze 72 → 60 am Anfang von Takt 3). Nach dem letzten
  Punkt gilt sein Wert bis zum Ende, gepunktet gezeichnet. Werte an den Punkten als Zahl („84“).

**Bedienung jeder Spur** (Tempo-Zeile und die Spuren des Instrument-Editors gleich, SV2 a):

| Geste | Wirkung |
|---|---|
| Klick auf die Linie, wo kein Punkt ist | neuer Punkt mit dem Wert der Linie an dieser Stelle, sofort ziehbar |
| Punkt ziehen | Stelle und Wert; die Stelle rastet auf Schritte |
| Shift+Klick auf einen Punkt | wird zum Sprung: zwei Punkte an derselben Stelle |
| Griff eines Sprungs senkrecht ziehen | Wert dieses Punkts |
| Strich eines Sprungs waagrecht ziehen | beide Punkte zusammen |
| Rechtsklick auf einen Punkt | löschen |
| Doppelklick auf einen Punkt | Feld für den Wert |

**Die Spuren des Instrument-Editors** (SV1 a): jede Spur zeigt ihre Vorgabe grau gestrichelt auf der wahren Höhe,
beschriftet — *Expression* „1.0 (Vorgabe)“ oben, *Sustain* „0 (Vorgabe)“ unten. Ein Pedal kann damit auch langsam
kommen oder gehen (Rampe), in der Skizze „Pedal langsam gehoben“.

**Zeiger:** über der Linie ohne Punkt Fadenkreuz mit Plus; über einem Punkt offene Hand, beim Ziehen geschlossene;
über dem Strich eines Sprungs Doppelpfeil waagrecht. Die Statuszeile nennt die Geste unter dem Zeiger.

**Zeichen:** grau gestrichelt = Vorgabe bis zum ersten Punkt; durchgezogen = aus Punkten; gepunktet = letzter Wert bis
zum Ende.

**Von Claude gesetzt, mit der Skizze gebilligt:** die Gesten (Shift+Klick für den Sprung, Rechtsklick löscht,
Doppelklick für den Wert), die Zeiger, der Hinweis in der Statuszeile, der Ort der Zeile unter dem Lineal, die Farben.
**Entschieden S265** (`Spielweisen_Konzept.md`): Form einer Rampe nach Friberg & Sundberg mit q je Rampe, Vorgabe 3
(TP1-1 a); Fermate als Sprung auf ein langsameres Tempo und zurück (TP1-2 a); Wertebereich der Zeile folgt dem Loop,
15 % Rand, mindestens ±20 BPM um das Feld (TP1-3 a); der Abdruck eines Clips trägt die Spur über seinen Takten,
verschoben auf seinen Anfang (TP1-4 a); jede Wiederholung spielt das Tempo an ihrer Stelle (TP1-5 a); im Composer
spielt jeder Loop seine Spur je Durchlauf von vorn, Länge aus der Spur (TP1-6 a, erweitert L2 b); kein eigenes Rubato
jetzt (TP1-7 a). Damit sind alle Umfangsfragen aus TP1 a entschieden.

**Gebaut (SPT-5, S267):** die Tempo-Zeile ist die Kopfzeile der Taktachse (`BarRuler`, Zeichnen und Gesten in
`BarRulerTempo.cpp`, die Logik ohne Widget in `loop/TempoRow`). Die Basis `lumi::ui::Axis` kennt dafür die Höhe
einer Kopfzeile in Prozent einer Zeile (`setHeaderShare`, Vorgabe 60 wie im Composer). Im Kopf „Tempo“, der
Wertebereich und „♩ = 72 from BPM“; die Rampen als Kurve nach der Tempoachse (Friberg & Sundberg mit dem q der Rampe),
an jedem Punkt die Zahl. Jede Änderung ist ein Undo-Schritt über das Loop-Panel (*Add tempo point*, *Move tempo point*,
*Add tempo jump*, *Move tempo jump*, *Change tempo point*, *Change ramp shape*, *Delete tempo point*, *Clear tempo*); Esc
bricht einen Zug ab. **Von Claude gesetzt (S267):** das Tempo auf ganze BPM beim Ziehen, eine Nachkommastelle im Feld
des Doppelklicks; ein Klick irgendwo in der Zeile setzt den Punkt auf die Linie (§4q: „mit dem Wert der Linie“), der Zug
danach bringt ihn auf die Höhe der Maus; die Zahl an einem Punkt nur, wo sein Tempo von dem des Punkts davor abweicht.

✅ **TZ1 a** (Patrik S267): **Die Krümmung q einer Rampe wählt man im Rechtsklick-Menü am Punkt, an dem sie beginnt:
*Ramp shape* mit „1 — even over the steps“, „2 — even in time“, „3 — as players do (default)“, gesperrt, wo keine Rampe
beginnt.** Grund: das Menü am Punkt trägt schon *Delete point*, die Haken zeigen das gewählte q ohne Dialog; q gehört
zur Rampe nach dem Punkt, nicht zum Punkt. Verworfen: b (Auswahl im Feld des Doppelklicks). Kippt, wenn q beim Eintragen
der Agogik (SPT-6) oft zusammen mit dem Tempo gesetzt wird.

✅ **TZ2 a** (Patrik S267): **Die Tempo-Zeile ist zwei Kanalzeilen hoch (72 px bei 100 %) und wächst mit dem
Höhen-Zoom.** Grund: TP1-3 a rechnete mit rund 64 px nutzbarer Höhe (Nocturne 132 → 120 ≈ 9 px); als Kopfzeile wie im
Composer (22 px) wären es rund 2 px. Verworfen: b (eine Kanalzeile, rund 4 px). Kippt, wenn das Loop-Panel meist so
niedrig angedockt ist, dass die zweite Kanalzeile fehlt — dann b oder eine Zeile, die sich ohne Punkte einklappt.

## 4r. MIDI-Dateien importieren (Stufe 35 — Entscheide MI1 a bis MI4 a, Skizze gebilligt, Patrik S300; erledigt S301)

**Anlass (NST1 a, Patrik S300):** neue Beispiele sollen aus MIDI-Dateien entstehen, ohne Skript. Nur Dateien; Live-Spiel mit
dem Keyboard ist eine eigene spätere Stufe (die Töne werden heute vorab gerechnet).

**Messung (S300)** an den 19 MIDI-Dateien auf der Platte — zwei notierte Rags von Mutopia, elf Klavierrollen mit spielbaren
Noten, sechs rohe Rollen-Scans (SUPRA `_raw`): auf dem Sechzehntelraster liegen notiert 100 %, eingespielt 3 bis 5 % der Noten;
Sustain in elf Dateien, nur mit zwei Werten; ein Tempo oder 19 bis 99 Wechsel; rund 29 bis 158 Takte; Töne außerhalb A0–C8 in
neun Dateien; keine Programmnummer in 15; kein Taktwechsel, kein Pitch Bend, kein Schlagzeug, keine Banddatei — diese Fälle
sind **ungemessen**.

✅ **MI1 a:** **beides — *Load...* macht aus einer `.mid` einen neuen Loop, *Import MIDI tracks...* setzt gewählte Spuren in
den offenen Loop** (umgerechnet wie eine `.lvtrack`, PE2 a). Verworfen: b (nur neuer Loop — jede einzelne Stimme bräuchte den
Umweg über *Export track...*). Kippt auf b, wenn nur ganze Stücke geladen werden.

✅ **MI2 a:** **die Zeiten genau übernehmen (Versatz am Anfang und Ende, N1 a), Einrasten als Schalter;** das Fenster zeigt den
Anteil der Noten auf dem Raster. Verworfen: b (immer einrasten — verschöbe an den Rollen rund 95 % der Töne), c (ohne
Schalter). Kippt auf c, wenn das Einrasten als Werkzeug in den Editor kommt.

✅ **MI3 a:** **je Spur ein Vorschlag aus einer festen Tabelle der 128 Programmnummern, änderbar und abwählbar;** ohne Angabe
`grand_piano`. Verworfen: b (alles `grand_piano`). Kippt auf b, wenn fast nur Klavierstücke importiert werden.

✅ **MI4 a:** **die erste Taktart gilt für den ganzen Loop, der Import meldet jeden Wechsel** — die Töne klingen zur richtigen
Zeit, nur die Taktstriche stimmen danach nicht. Verworfen: b (ablehnen). **c (Taktwechsel im Loop-Modell) kommt später als
eigene Erweiterung** (Patrik S300: „kann später noch erfolgen“) — sie ändert Achse, Editoren, Wiedergabe und Dateiformat.

**Von Claude gesetzt:** Stärke nach der üblichen MIDI-Kurve in dB (Quelle geprüft, siehe 35c); Sustain, Sostenuto, Expression und
Pitch Bend auf die vorhandenen Spuren, Una corda nur gemeldet bis 31f (seit 35f auf die Spur `unaCorda`, ME4 a); Töne außerhalb A0–C8 weggelassen und gezählt (nicht
geklemmt — `Loop::sanitize` klemmte sie sonst auf falsche Töne); Kanal 10 wird ein Drum-Muster, auf Schritte gerundet, mit der Zahl
der verschobenen Schläge; ein Stück über 64 Takte wird auf mehrere Muster geteilt; eigener Leser ohne External.

✅ **SK-MI1 a — Skizze des Fensters gebilligt** (Patrik S300, zweite Fassung): *Import MIDI as new loop* (über *Load...*) bzw.
*Import MIDI tracks into this loop*. Von oben nach unten: Dateiname, Länge, Taktart, Tempo mit Zahl der Wechsel · je Spur eine
Zeile mit Haken, Anspielen (die ersten Takte), Name — darunter klein, was sie mitbringt („with Sustain“, „channel 10“) —, Zahl
der Noten und der Auswahl des Instruments (rund die halbe Breite, wächst mit dem Fenster; *Browse...* öffnet *Instruments*; am
Schlagzeug ein Kit) · *Timing*: *As played* / *Snap to grid*, *Steps per beat* mit dem Anteil der Noten auf diesem Raster;
vorgewählt ist die kleinste Zahl, auf der fast alle Noten liegen, sonst 4 · die Meldungen schon vor dem Import · „3 of 4
tracks“, *Cancel*, *Import*. Beim Import in einen offenen Loop dazu *Start at bar*; Raster und Tempo des Loops bleiben,
Tempowechsel der Datei entfallen.

**Wie 35b gebaut ist (S300):** `loop/MidiFile.hpp` (`lumi::loop::midi::readMidi`), reines C++ ohne Qt. Format 0 und 1, auch in
der RIFF-Hülle; Format 2 wird abgelehnt. Eine Stimme sind die Noten eines Kanals in einer Spur; Regler, Pitch Bend und Programm
gelten dem Kanal, gleich in welcher Spur sie stehen (je Ausgang, Meta 0x21). Zeit in Sekunden (SMPTE) steht als 120 BPM. Namen
kommen als UTF-8 heraus (sonst als Latin-1 gelesen). Eine beschädigte Datei wird nicht ganz abgelehnt: sie gibt, was bis zum
Schaden lesbar ist (`damaged`, für die Meldung im Fenster). Geprüft: `test_LoopMidiFile` (9 Fälle, darin jede Kürzung
und jedes veränderte Byte einer Datei); an den 19 echten Dateien stimmen 111 423 Noten unter beiden Compilern mit einem
zweiten, unabhängigen Leser in Python überein (`LUMIVIZ_MIDI_FOLDER`, `LUMIVIZ_MIDI_REPORT`).

**Wie 35c gebaut ist (S300):** `loop/MidiLoop.hpp` — `suggestion` (Raster, Instrumente, Kit), `asLoop` (ein neuer Loop, je Stimme
ein Kanal), `insertTracks` (in einen offenen Loop, über `insertInto` der `.lvtrack`), `MidiMessages` für das Fenster.
- **Stärke:** 40 · lg(v / 127) dB, `laut` = (v / 127)². Die SoundFont-Spezifikation 2.01 wendet auf Anschlagstärke (§8.4.1),
  Volume (§8.4.5) und Expression (§8.4.7) dieselbe Kurve an, und die Expression des Loops rechnet schon mit 40 · lg e; für
  Volume und Expression nennt ein Beitrag im Forum der MIDI Association die Formel aus GM 2 (dort nicht am Original gelesen).
- **Schlag:** der Nenner der ersten Taktart; mehr als 16 Schläge oder über 400 BPM: doppelt so lange Schläge, unter 20 BPM
  halb so lange. In einen offenen Loop ist ein Viertel ein Schlag, außer beide Takte haben gleich viele.
- **Verläufe:** Werte dichter als ein Viertelschlag sind eine Bewegung (Linie), sonst springt es. Ein Pedal mit höchstens
  zwei Werten ist ein Schalter ab 64, sonst ein halbes. Pitch Bend nimmt den Bereich aus RPN 0. Volume steht am Fader
  (der lauteste Kanal 0 dB), spätere Änderungen gehen in die Expression; Modulation wird nur gemeldet.
- **Teilung** über 64 Takten: am Taktstrich, über den am wenigsten klingt (Noten und Pedal), frühestens nach 32 Takten.
- **Schlagzeug:** Rollen nach General MIDI; fehlt dem Kit eine Art, spielt eine verwandte (Crash → open hat, gemeldet).
  Vorgeschlagen wird `classic`, solange es 95 % der Schläge selbst spielt, sonst das Kit mit den meisten.
- **In einem offenen Loop mit Swing** heben die neuen Muster ihn für sich auf — die Datei bringt ihre Zeiten mit.
- Geprüft: `test_LoopMidiLoop` (11 Fälle); an den 19 Dateien klingt jede Note auf weniger als 0,001 ms genau, wo sie in der Datei
  steht, eine Note von rund 100 000 wird an der Teilung gekürzt.

**Wie 35d gebaut ist (S301):** `loop/MidiWindow.hpp` — ein Fenster mit zwei Titeln, modal; es bittet das Panel ums Anspielen und
hält das Ergebnis bereit, den Loop ändert nur das Panel.
- ***Load...*** nimmt `.mid`, `.midi`, `.rmi` (`LoopPanel::loadMidi`): der neue Loop hat keine Datei und gilt als ungespeichert.
  Ein Laden ist kein Schritt für Undo, wie bei einer `.lvloop`.
- ***Import MIDI tracks...*** steht im Menü der freien Fläche unter *Import track...* (`importMidiTracks`), ein Schritt für
  Undo. *Start at bar* ist mit dem Takt unter der Maus vorbelegt; *Steps per beat* zeigt das Raster des Loops und ist gesperrt.
- **Anspielen** (`midi::preview`): die ersten vier Takte ab dem Takt, in dem die Stimme beginnt, auch wenn sie abgewählt ist;
  in einen offenen Loop in dessen Tempo. Spielt der Loop, hält er dafür an — das Fenster ist modal, *Stop* wäre nicht zu
  erreichen. Führt der Composer den Ton, sind die Knöpfe gesperrt und sagen, warum.
- **Instrument:** die Liste nach Arten, die eigenen unter *My files*, zuletzt *Browse...* (das Fenster *Instruments*). Das Mausrad
  über der Liste rollt die Spuren und wechselt das Instrument nicht.
- Geprüft: `test_LoopMidiWindow` (3 Fälle, durch das Panel); Bilder mit `LUMIVIZ_MIDI_WINDOW_IMAGE=<datei.png>`, mit einer
  eigenen Datei über `LUMIVIZ_MIDI_WINDOW_FILE=<datei.mid>`.

**Beispiel (35e, S301):** `asset/loop/midi/band_demo.mid`, geschrieben von `make_band_demo.py` — eine eigene Komposition statt
einer fremden Datei: die Rechte sind damit geklärt, und sie trägt die Fälle, die die Messung an 19 Dateien nicht hatte
(Schlagzeug, mehrere Instrumente, Pitch Bend, Wechsel der Taktart). Eine **fremde** Banddatei ist weiter ungeprüft.

### MIDI-Export (Stufe 35f — Entscheide ME1 a bis ME5 a, Patrik S302; gebaut S302)

✅ **ME1 a:** Knopf ***Export MIDI...*** im Loop-Panel neben *Export audio...* (ganzer Loop) und im Menü eines Kanals
***Export track as MIDI...*** direkt unter *Export track...*. Beide öffnen direkt den Speichern-Dialog (Filter MIDI `*.mid`),
kein eigenes Fenster; der Dialog läuft über `BarRuler::askForFilePath`, Meldungen über die Bedienhilfe (in Tests
abfragbar); der Ordner des letzten MIDI-Exports wird gemerkt (`loop/lastMidiExportDir`, ohne ihn der des letzten
MIDI-Imports). Verworfen: b (MIDI als Format im Fenster *Export audio* — Rate, Bittiefe, Dither, Normalisieren und
Nachklang gelten nicht für MIDI). Kippt auf b, wenn der Export eigene Optionen braucht (Auswahl der Kanäle oder Takte).

✅ **ME2 a:** **Format 1.** Je Kanal des Loops eine Spur (Name = Kanalname) mit eigenem MIDI-Kanal (10 übersprungen);
Drum-Muster auf Kanal 10, Rollen auf GM-Tasten (Umkehrung der Rollentabelle des Imports). Wiederholungen ausgeschrieben,
Clips über die Zeit, wie der Rechenkern sie spielt (`Loop::timeline`, Swing, Versatz). Ausgeschaltete Kanäle fehlen;
eingefrorene Clips liefern ihre Noten. Mehr als 15 Kanäle mit Noten teilen sich Kanäle — gemeldet. Vorn eine Spur mit
Titel, Tempo und Taktart. Verworfen: b (je Stimme eines Musters eine Spur — der Import machte daraus je Stimme einen
Kanal). Kippt auf b, wenn die Datei vor allem einem Notensatz mit getrennten Händen dienen soll.

✅ **ME3 a:** **alles, was der Import liest, in Umkehrung:** 960 Ticks je Viertel mit dem Versatz der Noten; Velocity
v = round(127 · √laut), 1 … 127; Tempo-Spur (Rampen als Stufen je Schritt); Taktart; Sustain 64, Sostenuto 66, Una corda 67;
Expression 11; Pitch Bend mit RPN 0 = *Pitch range* des Instruments; Fader → 7, Pan → 10; Programmwechsel. Weggelassen und
gemeldet (`MidiExportMessages`): Wave-Clips, Effekte, Artikulationen, Bend einer Saite (`Note::bend`). Verworfen: b
(nur Noten, Tempo und Taktart — der Loop verlöre auf dem Weg hin und zurück Pedale, Expression, Pitch und Fader). Kippt
auf b, wenn diese Werte in einer Ziel-Anwendung falsch wirken.

✅ **ME4 a:** **Programm:** das erste der Tabelle `instrumentForProgram`, das zum Instrument führt; sonst nach seiner Art;
sonst 0. Dazu je Spur ein Text (Meta 0x01) `lumiviz:instrument=<Ref>` bzw. `lumiviz:kit=<Ref>` — der Import wählt
damit Instrument und Kit vor, wenn es sie gibt. Una corda 67 setzt der Import jetzt auf die Spur `unaCorda`, wenn das
gewählte Instrument sie kennt; `MidiMessages::softPedal` zählt nur noch an Instrumenten ohne sie. Verworfen: b (nur das
Programm — Instrumente ohne Zeile der Tabelle kämen nicht zurück). Kippt auf b, wenn eine Ziel-Anwendung den Text stört.

✅ **ME5 a:** Das Panel merkt sich die geladene MIDI-Datei (`loadMidi`); *Save* und *Save As...* schlagen
`<Basisname>.lvloop` im letzten Loop-Ordner vor. Fehlt der Titel in den Tags, wird er der Basisname (so tat es der Import
schon). Der Name beim MIDI-Export: Basisname der Loop-Datei, sonst Titel, sonst Name der MIDI-Datei, sonst „untitled“; für
einen Kanal „<Name> - <Kanal>“. Nach dem ersten Speichern oder dem Laden einer anderen Datei gilt der gemerkte Name nicht
mehr. Verworfen: b (im Ordner der MIDI-Datei — MIDI liegen in einem Download-Ordner, Loops bei den Loops). Kippt auf b,
wenn Loops bewusst neben ihrem MIDI gesammelt werden.

**Wie 35f gebaut ist (S302):**
- `loop/MidiWriter.hpp` — `writeMidi`, reines C++: die Umkehrung von `readMidi`. Spur 0 trägt Titel, Tempo,
  Taktart; Regler, Pitch Bend und Programme eines Kanals stehen in der Spur seiner ersten Stimme. Zu einer Zeit: Meta,
  Tempo, Note-Off, Programm, Regler, Pitch Bend, Note-On. Für eine Datei, wie der Leser sie liefert, gilt
  `readMidi(writeMidi(d)) == d` (`MidiFile::operator==` neu, `MidiVoice::texts` neu — die Texte jeder Spur).
- `loop/MidiExport.hpp` — `asMidi(loop, titel, onlyChannel)` gibt die `MidiFile` und die Meldungen. Die Zeit jeder Note geht
  über die Millisekunden des Rechenkerns (Swing und Versatz mit der Länge des Schritts an seiner Stelle, Dauer über
  `TempoMap::durationMs`) in Ticks; innerhalb eines Schritts läuft die Datei mit dem mittleren Tempo des Schritts, so stimmen
  die Zeiten an jedem Schritt. Linien (Expression, Pitch, ein halbes Pedal) werden je Achtel eines Schlags abgetastet — der
  Import liest Werte, die dichter als ein Viertelschlag folgen, als Linie; vor einem Sprung steht der Wert von links.
  Eine Spur, die keines der Muster des Kanals setzt, schreibt keine Werte. Zwei Noten derselben Taste in einer Spur
  überlappen nicht (die frühere endet, wo die spätere beginnt; an derselben Stelle bleibt die lautere — wie der Import).
  An Drum-Clips geht die Kurve *Expression* des Clips in die Stärke (e², SK9 a), ebenso die Lautstärke eines Musters.
  Der Fader: 0 dB = 127, liegt ein Kanal darüber, steht der lauteste auf 127 (40 · lg).
- Drum-Spuren auf Tasten: zuerst nach dem Namen der Taste (so nennt der Import seine Spuren), dann nach der Rolle, dann nach
  ihrer Art, sonst eine freie Taste für Percussion; je Kanal jede Taste einmal.
- Panel und Achse: `LoopPanel::exportMidi`, `suggestedName`; `BarRuler::midiExportRequested`. *Save* fragt seit 35f über
  `BarRuler::askForFilePath` (vorher `QFileDialog` direkt).
- Geprüft: `test_LoopMidiExport` (6 Fälle): eine Datei hin und zurück Byte für Byte über den Leser; ein Loop (Klavier mit
  Sustain, Expression und Una corda, Flöte mit Pitch, Drums aus `classic`, ein Tempo-Sprung, Wiederholungen, ein
  ausgeschalteter Kanal) durch Export, Leser, `suggestion` und `asLoop` zurück — **Zeit 0 Ticks Abweichung, Stärke höchstens
  0,37 von 127 Stufen, Expression 0,004, Pitch 0**, Fader −6 dB auf 0,02 dB, Instrumente und Kit über die Texte; Swing und
  Tempo-Rampe gegen den Rechenkern — **Schritte auf 0,0003 ms, Noten auf 0,28 ms** (ein halber Tick); Meldungen, ein Kanal
  allein, 17 Kanäle; durch das Panel (Knopf, Menü, *Save* nach ME5 a). Bilder mit `LUMIVIZ_MIDI_EXPORT_IMAGE=<datei.png>`.

**Tabelle der 128 Programme** (MI3 a; Vorschlag, je Spur änderbar — `instrumentForProgram`). Seit 36-10c nimmt der Import für
String Ensemble 1 und 2 (49, 50) je Stimme die höchste Gruppe, die alle ihre Noten spielt: `violin_section` ab G3, `viola_section`
ab C3, `cello_section` ab C2; sonst gilt die Tabelle. Seit 37-9 (S326) bekommt eine Stimme der Rohrblätter (65 bis 72) `synth_sax`, wenn sie Noten außerhalb des gerechneten Umfangs hat. Dasselbe gilt seit 38-9 (S331, FL40 a, FL41 a) für Flute (`synth_flute`), Shakuhachi (`sampled_shakuhachi`) und Church Organ (`organ`); Piccolo, Recorder, Pan Flute, Whistle, Blown Bottle und Ocarina haben kein eigenes Modell und behalten ihren früheren Klang.

| Nr. | General MIDI | Instrument | Nr. | General MIDI | Instrument |
|---|---|---|---|---|---|
| 1 | Acoustic Grand Piano | `grand_piano` | 65 | Soprano Sax | `soprano_saxophone` |
| 2 | Bright Acoustic Piano | `upright_piano` | 66 | Alto Sax | `alto_saxophone` |
| 3 | Electric Grand Piano | `electric_grand_piano` | 67 | Tenor Sax | `tenor_saxophone` |
| 4 | Honky-tonk Piano | `honky_tonk_piano` | 68 | Baritone Sax | `synth_sax` |
| 5 | Electric Piano 1 | `tine_electric_piano` | 69 | Oboe | `oboe` |
| 6 | Electric Piano 2 | `reed_electric_piano` | 70 | English Horn | `synth_sax` |
| 7 | Harpsichord | `harpsichord` | 71 | Bassoon | `bassoon` |
| 8 | Clavi | `clavinet` | 72 | Clarinet | `clarinet` |
| 9 | Celesta | `celesta` | 73 | Piccolo | `synth_flute` |
| 10 | Glockenspiel | `glockenspiel` | 74 | Flute | `flute` |
| 11 | Music Box | `celesta` | 75 | Recorder | `synth_flute` |
| 12 | Vibraphone | `vibraphone` | 76 | Pan Flute | `synth_flute` |
| 13 | Marimba | `marimba` | 77 | Blown Bottle | `sampled_alto_flute` |
| 14 | Xylophone | `xylophone` | 78 | Shakuhachi | `shakuhachi` |
| 15 | Tubular Bells | `tubular_bells` | 79 | Whistle | `synth_flute` |
| 16 | Dulcimer | `dulcimer` | 80 | Ocarina | `sampled_alto_flute` |
| 17 | Drawbar Organ | `organ` | 81 | Lead 1 (square) | `lead` |
| 18 | Percussive Organ | `house_organ` | 82 | Lead 2 (sawtooth) | `super_saw` |
| 19 | Rock Organ | `organ` | 83 | Lead 3 (calliope) | `lead` |
| 20 | Church Organ | `pipe_organ` | 84 | Lead 4 (chiff) | `lead` |
| 21 | Reed Organ | `harmonium` | 85 | Lead 5 (charang) | `hoover` |
| 22 | Accordion | `accordion` | 86 | Lead 6 (voice) | `vocal_lead` |
| 23 | Harmonica | `harmonica` | 87 | Lead 7 (fifths) | `fifth_pad` |
| 24 | Tango Accordion | `accordion` | 88 | Lead 8 (bass + lead) | `lead` |
| 25 | Acoustic Guitar (nylon) | `classical_guitar` | 89 | Pad 1 (new age) | `warm_pad` |
| 26 | Acoustic Guitar (steel) | `guitar` | 90 | Pad 2 (warm) | `warm_pad` |
| 27 | Electric Guitar (jazz) | `jazz_guitar` | 91 | Pad 3 (polysynth) | `trance_lead` |
| 28 | Electric Guitar (clean) | `clean_guitar` | 92 | Pad 4 (choir) | `female_choir` |
| 29 | Electric Guitar (muted) | `muted_guitar` | 93 | Pad 5 (bowed) | `warm_pad` |
| 30 | Overdriven Guitar | `overdrive_guitar` | 94 | Pad 6 (metallic) | `warm_pad` |
| 31 | Distortion Guitar | `overdrive_guitar` | 95 | Pad 7 (halo) | `hum_pad` |
| 32 | Guitar Harmonics | `overdrive_guitar` | 96 | Pad 8 (sweep) | `warm_pad` |
| 33 | Acoustic Bass | `upright_bass` | 97 | FX 1 (rain) | `cascade` |
| 34 | Electric Bass (finger) | `finger_bass` | 98 | FX 2 (soundtrack) | `fifth_pad` |
| 35 | Electric Bass (pick) | `finger_bass` | 99 | FX 3 (crystal) | `bell` |
| 36 | Fretless Bass | `round_bass` | 100 | FX 4 (atmosphere) | `angel_harp` |
| 37 | Slap Bass 1 | `slap_bass` | 101 | FX 5 (brightness) | `trance_pluck` |
| 38 | Slap Bass 2 | `slap_bass` | 102 | FX 6 (goblins) | `ghost` |
| 39 | Synth Bass 1 | `bass` | 103 | FX 7 (echoes) | `cascade` |
| 40 | Synth Bass 2 | `acid_bass` | 104 | FX 8 (sci-fi) | `alien_choir` |
| 41 | Violin | `violin` | 105 | Sitar | `oud` |
| 42 | Viola | `viola` | 106 | Banjo | `ukulele` |
| 43 | Cello | `cello` | 107 | Shamisen | `koto` |
| 44 | Contrabass | `synth_strings` | 108 | Koto | `koto` |
| 45 | Tremolo Strings | `synth_strings` | 109 | Kalimba | `kalimba` |
| 46 | Pizzicato Strings | `pizzicato_violin` | 110 | Bag Pipe | `harmonium` |
| 47 | Orchestral Harp | `concert_harp` | 111 | Fiddle | `violin` |
| 48 | Timpani | `timpani` | 112 | Shanai | `synth_sax` |
| 49 | String Ensemble 1 | `synth_strings` | 113 | Tinkle Bell | `glockenspiel` |
| 50 | String Ensemble 2 | `synth_strings` | 114 | Agogo | `cowbell` |
| 51 | Synth Strings 1 | `synth_strings` | 115 | Steel Drums | `steel_drum` |
| 52 | Synth Strings 2 | `warm_pad` | 116 | Woodblock | `clave` |
| 53 | Choir Aahs | `female_choir` | 117 | Taiko Drum | `bass_drum` |
| 54 | Voice Oohs | `hum_pad` | 118 | Melodic Tom | `low_tom` |
| 55 | Synth Voice | `vocal_lead` | 119 | Synth Drum | `drum_tom` |
| 56 | Orchestra Hit | `chord_stab` | 120 | Reverse Cymbal | `reverse_swell` |
| 57 | Trumpet | `trumpet` | 121 | Guitar Fret Noise | `muted_guitar` |
| 58 | Trombone | `trombone` | 122 | Breath Noise | `wind_voices` |
| 59 | Tuba | `trombone` | 123 | Seashore | `ghost` |
| 60 | Muted Trumpet | `trumpet` | 124 | Bird Tweet | `siren` |
| 61 | French Horn | `brass` | 125 | Telephone Ring | `bell` |
| 62 | Brass Section | `brass` | 126 | Helicopter | `ghost` |
| 63 | Synth Brass 1 | `brass` | 127 | Applause | `drum_clap` |
| 64 | Synth Brass 2 | `brass` | 128 | Gunshot | `drum_snare` |

| Schritt | Inhalt | Stand |
|---|---|---|
| 35a | Skizze des Fensters | erledigt 2026-12-21 (S300, SK-MI1 a) |
| 35b | MIDI-Leser mit Tests, auch an beschädigten Dateien | erledigt 2026-12-21 (S300, `test_LoopMidiFile`) |
| 35c | Umsetzung in den Loop: Noten, Stärke, Tempo, Spuren, Teilung, Schlagzeug | erledigt 2026-12-21 (S300, `test_LoopMidiLoop`) |
| 35d | Fenster, *Load...*, *Import MIDI tracks...*, Undo | erledigt 2026-12-21 (S301, `test_LoopMidiWindow`) |
| 35e | Abschluss: Handbuch, Sichttest-Liste, ein Beispiel mit geklärten Rechten | erledigt 2026-12-21 (S301, Handbuch 1.215.0) |
| 35f | MIDI-Export: ganzer Loop und ein Kanal, Una corda im Import, Name beim Speichern (ME1 a bis ME5 a) | erledigt 2026-12-22 (S302, `test_LoopMidiExport`, Handbuch 1.217.0) |

## 5. Stufen

| Stufe | Inhalt | Stand |
|---|---|---|
| 1 | Dieses Konzept | S108 |
| 2 | **Beleg:** BASS nimmt eine selbst rechnende Quelle im Mixer an, die Schläge kommen auf das Sample genau (`test_LoopEvidenceAudio.cpp`). Scheitert er, kommt L1 noch einmal auf den Tisch. | S108, siehe §6 |
| 3 | **Kern ohne Ton und ohne Fenster:** Modell, Lesen und Schreiben der `.lvloop`, Rechenkern; Unit-Tests über die gerechneten Samples | S108 gebaut; **am selben Tag auf das Arrangement umgebaut** (Fassung 2, §4); `test_LoopCore.cpp`, zwölf Fälle |
| 4 | **Kit:** Skript und WAV-Dateien unter `asset/` | S108: `asset/loop/kit/` (sechs Klänge, `make_kit.py`), Beispiel `asset/loop/drums_demo.lvloop`; an einer Hörprobe gehört (Patrik: klingt gut) |
| 5a | **Wiedergabe, Unterbau:** Naht in `IAudioEngine` (`IAudioGenerator`, `mixerAddGenerator`, `decodeStereo`), `SoundGenerator` (die Quelle im Mixer), `Kit` (Klänge finden und laden) | S108 gebaut, §4a; `test_LoopPlayback.cpp`, sechs Fälle; in der App noch nicht zu hören |
| 5b | **Wiedergabe in der App:** der Loop übernimmt den Ton (Rangfolge aus L4), die Visuals lesen von ihm; dazu ein erstes Panel mit Laden und Play | S108 gebaut, §4b; `test_LoopPlayer.cpp`, acht Fälle; **im Programm noch nicht gehört und nicht gesehen** |
| 6a | **Loop-Panel als Arrangement:** Kanäle, Zeitachse in Takten, Drumkit-Clips anlegen, verschieben, verlängern, kürzen, kopieren; Datei-Zeile mit New, Save, Save As; Undo | S109 gebaut, §4c: die gemeinsame Basis `Axis` (W1 b; 33 Bilder der Zeitachse vor und nach dem Umbau bytegleich, `test_AxisImages.cpp`), darauf `BarRuler`, `Editing` und das Panel; `test_LoopArrangement.cpp`, sieben Fälle; **im Programm noch nicht gesehen** |
| 6b | **Drum-Editor als eigenes Fenster:** das Raster, Kit je Muster, Lautstärke je Schritt; „Basis bearbeiten" und „in neue Basis umwandeln" (L8 a); Anzeige der Summe (L6 a) | S109 gebaut, §4d; `test_LoopDrumEditor.cpp`, sieben Fälle, dazu zwei in `test_LoopPlayer.cpp`; **im Programm noch nicht gesehen und nicht gehört** |
| 6c | **Audio Browser** zeigt `.lvloop`, Doppelklick lädt ins Loop-Panel | S109 gebaut (§3.3); ein Fall in `test_PaletteUi.cpp`, einer in `test_LoopArrangement.cpp`; **im Programm noch nicht gesehen** |
| 7 | **Composer:** `.lvloop` als Clip im Audio-Kanal, Wiederholen bis zum Clip-Ende, Zeichnung des Clips, Ziehen aus dem Audio Browser; dazu Tags (T2) und die Verbindung zum Loop-Panel (L7 a) | S109 gebaut, §4e, Messung §6a; zwei Fälle in `test_LoopPlayer.cpp` (ohne Ton), zwei in `test_LoopPlayback.cpp` (mit sehr leisem Ton), dazu Tags und Verbindung im Panel-Fall von `test_LoopArrangement.cpp`; **im Programm noch nicht gesehen und nicht gehört** |
| 8 | **Abschluss:** Doku, Benutzerhandbuch, Vorlage für den Sichttest | S109: Benutzerhandbuch 1.115.0 (§16 Loop neu, Audio Browser, Loops als Clips), `Audio_System.md` 1.3.0 (§6a Mixer und wer den Ton hat), Vorlage `asset/sichttest/composer_K_loop.lvcomp` mit `asset/sichttest/loop/beat_A.lvloop` (an `test_ComposerTemplates.cpp` gebunden), Liste `Sichttest_Composer_10_Loop.md` (lokal, 56 Punkte). S110: die Rückfrage beim Beenden (§4c) und drei Aktionen der Sichttest-Steuerung für das Panel Loop (`loop_laden`, `loop_wiedergabe`, `loop_editor`; `loop/SichttestActions`, ein Fall in `test_LoopPlayer.cpp`). Offen: ein eigenes Icon für `.lvloop`; das Kit im Release-Paket |
| 9a | **Instrument-Clip, Kern:** Noten im Modell und in der Datei, sieben gerechnete Instrumente (I1 c; Strings, Violine, Piano, Gitarre …, Wunsch Patrik S110), Noten im Rechenkern | S110 gebaut, §4f; `test_LoopInstrument.cpp`, sechs Fälle ohne Ton; Beispiel `asset/loop/instrument_demo.lvloop`; **nicht gehört** — die Instrumente sind nach Rechnung eingestellt |
| 9b | **Instrument-Editor:** die Piano-Rolle als eigenes Fenster (Skizze gebilligt, §4f), **New instrument clip** im Loop-Panel, eine Taste spielt den Ton an | S110 gebaut, §4f; `test_LoopInstrumentEditor.cpp` (zwei Fälle ohne Fenster; `LUMIVIZ_INSTRUMENT_EDITOR_IMAGE=<datei.png>` legt ein Bild ab), ein Fall in `test_LoopPlayer.cpp`; Benutzerhandbuch §16; **im Programm noch nicht gesehen und nicht gehört** |
| 10a | **Instrumente als Dateien** (I2 b, I3 a): das Format `.lvinst`, die sieben mitgelieferten unter `asset/loop/instruments`, ein Muster nennt ein eigenes beim Pfad | S110 gebaut, §4f; `test_LoopInstrument.cpp` (ein Fall dazu, die übrigen lesen jetzt die Dateien); die Hörproben und das Beispiel klingen wie vorher — die Werte sind dieselben |
| 10b | **Instrument-Creator:** das Fenster, das die Bausteine offenlegt (Skizze gebilligt, §4f), **Edit instrument...** und **Load instrument...** im Instrument-Editor | S110 gebaut, §4f; zwei Fälle in `test_LoopInstrumentEditor.cpp` (ohne Fenster; `LUMIVIZ_INSTRUMENT_CREATOR_IMAGE=<datei.png>` legt ein Bild ab), dazu das Anspielen im Panel-Fall von `test_LoopPlayer.cpp`; Benutzerhandbuch §16; **im Programm noch nicht gesehen und nicht gehört** |
| 10c | **Instrumente aus Schichten** (Wunsch Patrik S110): mehrere Sätze Einstellungen in einem Instrument, je Schicht Level, Transpose, Start offset und Drive (E1 a); die Spalte Layers im Creator; Fassung 2 der `.lvinst` (F1 a) | S111 gebaut, §4f; `test_LoopInstrument.cpp` (ein Fall zu Schichten und Fassung 2, einer zu den fünf Beispielen), `test_LoopInstrumentEditor.cpp` (ein Fall zum Creator mit Schichten); sechzehn Instrumente aus Schichten und fünf Beispiel-Loops (`asset/loop/make_examples.py`); **im Programm noch nicht gesehen und nicht gehört** |
| 11 | **Instrumente aus Samples:** eine Tondatei, je Note in der Tonhöhe umgerechnet (I1 c); als Art von Schicht, mit Root note, Fine tune und Detect (§4h) | Skizze gebilligt (S115), S1 a, S2 a; **11a Schritt 1 gebaut** (der Kern ohne Fenster, `.lvinst` Fassung 4), **Schritt 2 gebaut** (der Creator: Waveform Sample, File..., das Bild der Aufnahme) — im Programm noch nicht gesehen und nicht gehört, **Schritt 3 gebaut** (Detect, Reference tone) — **11a ist gebaut**, Liste 10 Abschnitt Q; **11b Schritt 1 gebaut** (aufnehmen über die Engine, zuschneiden, WAV — ohne Fenster), **Schritt 2 gebaut** (das Fenster Record sample), **Schritt 3 gebaut** (Record... im Creator) — **11b ist gebaut**, im Programm noch nicht gesehen und nicht gehört, Liste 10 Abschnitt R; offen 11b Record sample, 11c Drum-Editor (Entscheid davor); Multisamples vorgemerkt — vorziehen, wenn Tests an Sample-Instrumenten es verlangen |
| 12 | **Effekte am Clip** (E2 b): Reverb, Echo, Distortion je Clip, für Drumkit- und Instrument-Clips; mehrere Clips markieren; der Rechenkern bekommt dafür ein Gedächtnis | S113: Skizze gebilligt (§4g), Format entschieden (F2 a). **12a gebaut:** Modell und Datei in Fassung 3 (§4), ein Fall mit sechs Teilen in `test_LoopCore.cpp`; nichts davon zu hören oder zu sehen. **12b Teil 1 gebaut:** die Rechenbausteine `loop/Effects` und die Messung ihrer Last (G1 b, §4g), `test_LoopEffects.cpp`, sieben Fälle ohne Ton; **12b Teil 2 gebaut:** Busse im Rechenkern, die Ketten im Klangerzeuger mit Sprung-Regel und Übergabe des Nachklangs (§4g), fünf Fälle dazu in `test_LoopEffects.cpp`, das Beispiel `asset/loop/effects_demo.lvloop` mit einem Fall in `test_LoopInstrument.cpp`; **zu hören, aber nicht gehört** — einstellen lässt es sich noch nur in der Datei. **12c gebaut:** mehrere Clips markieren, als Gruppe ziehen, kopieren, löschen, die Marke fx (§4g), zwei Fälle in `test_LoopArrangement.cpp`; **im Programm nicht gesehen**. **12d gebaut:** das Fenster Clip effects und Effects... im Menü (§4g), `test_LoopClipEffects.cpp`, zwei Fälle; **im Programm nicht gesehen und nicht gehört**. **12e gemacht:** Benutzerhandbuch 1.122.0 (§16: Effekte am Clip, mehrere Clips markieren, das Beispiel), die Liste `Sichttest_Composer_10_Loop.md` (lokal) um Abschnitt F (F0 bis F17) und U25 bis U31; voller Lauf 1061 / 1061, 0 Skips (Testing-MSVC). **Stufe 12 ist gebaut.** Im Programm: Patrik hat F0 bis F4 der Liste 10 geprüft (S113) — „sind alle ok": die Marke fx, der Loop mit und ohne Effekte gehört, das Fenster Clip effects, ein Regler im Lauf. Im Gespräch gemeldet, ohne Testlog; mehr als dieses Wort ist nicht belegt. **F5 bis F17 und die Urteile U25 bis U31 sind offen.** Offen aus der Stufe außerdem: die Last im Ton-Thread mit vielen Clips; der Loop-Clip mit Effekten im Composer ohne eigenen Testfall. |
| 13 | **Mehrfachauswahl in Drum- und Instrument-Editor:** mehrere Schritte oder Noten markieren, kopieren, einfügen, verschieben (§4i) | S113: Skizze gebilligt (§4i), Entscheide V1 a, V2 a, V3 a, dazu das Drehen im Kreis mit Alt+Pfeil. **13a gebaut:** die Regeln als reine Funktionen (`loop/Auswahl`), `test_LoopSelection.cpp`, fünf Fälle; **13b gebaut:** im Drum-Editor markieren (Shift+Ziehen, Ctrl+Klick, Ctrl+A), Ctrl+C / X / V / D, Entf, Pfeiltasten, Alt+Pfeil, die Einfügemarke, das Menü, die Hinweiszeile (§4i); ein Fall mit sieben Teilen in `test_LoopDrumEditor.cpp`; **im Programm nicht gesehen**. **13c gebaut:** dasselbe im Instrument-Editor, dazu das Ziehen mehrerer Noten als Gruppe (§4i); ein Fall mit sechs Teilen in `test_LoopInstrumentEditor.cpp`; **im Programm nicht gesehen**. **13d gemacht:** der Haken „Right-click deletes" in beiden Editoren (Wunsch Patrik, §4i); Benutzerhandbuch 1.123.0 (§16: mehrere Schritte und Noten zugleich); die Liste `Sichttest_Composer_10_Loop.md` (lokal) um Abschnitt M (M0 bis M16) und U32 bis U36; voller Lauf 1068 / 1068, 0 Skips (Testing-MSVC) im zweiten Anlauf — der erste brach im 267. Fall ab, ohne fehlgeschlagene Prüfung (nach der Reihenfolge der Liste ein Composer-Fall „S102 Zeitachse", die ein echtes Fenster öffnen; einzeln fünfmal grün; Ursache nicht untersucht). **Stufe 13 ist gebaut — im Programm nicht gesehen.** |
| 14 | **Palette der Instrumente** (P1 a): Fenster Instruments nach Art, mit Suche, Genre, Anspielen (§4h) | Skizze gebilligt (S114), F3 b, P2 a; **14a gebaut** (Modell, Fassung 3, die 49 Dateien, eigene Instrumente), **14b gebaut** (Creator: Type, Genres, Description, Save als eigene Kopie), **14c gebaut** (das Fenster, Browse...); **im Programm noch nicht gesehen und nicht gehört** — Liste 10, Abschnitt P |
| 15 | **Wave-Clips** (Tonspuren wie Gesang) und **Autotune** am Clip (§3.2, §4p) | erledigt 2026-11-02 (S171; voller Lauf 1753 / 1753 unter Release-clang und Testing-MSVC) |
| 16 | **Signal path:** Filter und Effekte als Reihe von Bausteinen, je Schicht im Creator und je Clip (§4j) | S117: Skizzen gezeigt, Entscheide K1 a bis K4 a; S118: Baustufen freigegeben (B1 a), **16a gebaut** (Modell und Dateien, `.lvinst` 7, `.lvloop` 5), **16b gebaut** (der Klangerzeuger rechnet die Reihe; alte Dateien Bit für Bit gleich), **16c gebaut** (der Creator zeigt die Zeile Signal path; Skizze gebilligt, S1 a), **16d gebaut** (Clip effects zeigt die Reihe, Filter als vierter Baustein; K5 a), **16e gebaut** (Kick mit Drive hinter der Envelope, Clap mit zwei Filtern, neu gegen das Kit gemessen); **Stufe 16 fertig** — im Programm ungesehen und ungehört; offen die Hi-Hat-Schwingung, nach Patriks Ohr |
| 17 | **Ein Sample bearbeiten:** Edit... an einer Sample-Schicht öffnet das Sample im Fenster der Aufnahme; Save und Save as... statt Namensfeld; Kit und freie Dateien schreibgeschützt (§4k) | S119: Skizze gebilligt, Entscheide M1 a, M2 b, M2b a, M3 a, M4 a; Baustufen freigegeben (B2 a); **17a gebaut** (das Fenster: `edit`, Save und Save as..., die Rückfragen; ein Fall mit fünf Teilen in `test_LoopRecordingWindow.cpp`) ; **17b gebaut** (der Knopf Edit... im Creator, Sample start und Schleife rücken mit, die Grenze von 30 Sekunden; im Fall zur Sample-Schicht in `test_LoopInstrumentEditor.cpp`) ; **17c gemacht** (Benutzerhandbuch 1.148.0, Liste 10 Abschnitt D, voller Lauf 1153 / 1153); **Stufe 17 fertig — im Programm ungesehen** |
| 21 | **Kits als eigene Einheit** (§4l): Rollen, `.lvkit`, Knopf Kit im Drum-Editor, Fenster Kits, vierzehn mitgelieferte Kits | S123: Entscheide K1 a bis K9 a, Skizzen gebilligt (Drum-Editor gezeigt, Fenster Kits K8 a); **21a gebaut** (`loop/DrumKit`: Rollen lesen, schreiben, raten, nummerieren; `.lvkit` Fassung 1; Ablage mitgeliefert und eigen; Kitwechsel nach K2 a und K5 a; `deviates`; `kitFromPattern`; in der `.lvloop` die freiwilligen Felder `role` und `kit`; Bereich Kits in Export und Import; zehn Kits aus `asset/loop/kits/make_kits.py`, Volume nach Messung; `test_LoopKits.cpp`, sieben Fälle) ; **21b gebaut** (Drum-Editor: Knopf Kit mit Menü, „(changed)", Zeile mit dem Ergebnis, Etikett Role je Spur, Add track mit den Rollen des Kits, Save as kit...; ein Fall in `test_LoopDrumEditor.cpp`, `LUMIVIZ_DRUM_KIT_IMAGE`) ; **21c gebaut** (S124: das Fenster Kits, `loop/KitWindow`; die Auswahl Sound als Bauteil `loop/SoundSelection`; Edit kits... im Drum-Editor; `LoopPanel::playStrikes`; die zuletzt geöffneten Loops; `test_LoopKitWindow.cpp`, drei Fälle, `LUMIVIZ_KIT_WINDOW_IMAGE`; im Programm ungesehen) ; **21d gebaut** (S124, Entscheide D1 a bis D6 a: 37 Stereo-Samples aus DrumGizmo, drei gerechnete Besen, Rock'n'Roll, Hardrock, Heavy Metal, Jazz Brushes, Brush Swing; vierzehn Kits) ; **21e gemacht** (S124: Icon `lumiviz_lvkit.ico` — Entscheid I2 a, Fassung A: Snare von der Seite mit gekreuzten Sticks, am Vorschaublatt aus drei gewählt; am Knopf Kit und in Import data; `register_file_icons.ps1` mit `.lvkit`; Benutzerhandbuch 1.163.0 §16 „Kits", §17; Liste `Sichttest_Kits.md` (lokal); voller Lauf 1215 / 1215, 0 Skips) — **Stufe 21 fertig**, im Programm ungesehen bis auf Patriks ersten Blick (K10 a) |
| 22 | **Kurze Muster, Auffüllen, Kopie mit Zeitraum, Springen** (§4m) | S124: Entscheide B1 a, B2 a, B3 a, B4 b; gebaut; `test_LoopBarsJump.cpp`, vier Fälle; Benutzerhandbuch 1.165.0; **im Programm ungesehen** |
| 18 | **Pan je Schicht und acht Schichten je Instrument** — die erste Stufe aus [Shape_Konzept.md](Shape_Konzept.md) §6a und §14 (Klang aus einer Form; die Stufen 19 und 20 stehen dort) | S120: Entscheid Z3 a (S119) und „Grenze auf acht" (Patrik S120, davor gemessen); **gebaut:** `Layer::pan` mit dem Gesetz von Spur und Muster (links `min(1, 1 − pan)`, rechts `min(1, 1 + pan)`), `kLayersMax` 8, `.lvinst` Fassung 8; im Creator der Regler **Pan** im Kasten Level, der Kasten nennt ihn neben der Mitte; alte Instrumente rechnen Bit für Bit wie vorher (`test_LoopValues` unverändert grün); ein neuer Fall in `test_LoopInstrument.cpp`, Ergänzungen in `test_LoopInstrumentEditor.cpp`; Benutzerhandbuch 1.153.0, Liste 10 Abschnitt V; **im Programm ungesehen und ungehört** |
| 33 | **Muster, Clips und Spuren als Dateien** (§4o): `.lvpattern`, `.lvclip`, `.lvtrack`, Umrechnung des Rasters, Import und Export an der Taktachse | S167: Entscheide PE1, PE1-1 a, PE2 a, PE3 b, LC1 a; gebaut 33a–33f, Benutzerhandbuch 1.204.0; Sichttest offen |
| 27 | **Lautstärke im Loop** (§4n): Messung nach `audio/`, Instrumente und Kits auf einen Bezug, Fader je Kanal, Limiter, *Match level* | S139: Entscheide LL1 a bis LL14 a; gebaut 27a bis 27g — der volle Lauf steht aus (Patrik) |
| 35 | **MIDI-Dateien importieren** (§4r) und exportieren (35f) | erledigt 2026-12-22 (S302, `test_LoopMidiExport`) |

---

## 6. Beleg aus Stufe 2

`test_LoopEvidenceAudio.cpp`, zwei Fälle, grün in Testing-MSVC
(S108, ein Lauf einzeln, danach im vollen Lauf). BASS 2.4.17. **L1 a trägt.**

**Ohne Gerät, im dekodierenden Mixer** (die Quelle rechnet Klicks im Abstand
von 5513 Abtastwerten):

| Frage | Ergebnis |
|---|---|
| Nimmt BASSmix eine Quelle mit Rückruf (`BASS_StreamCreate`) an? | ja |
| Kommen die Klicks auf den Abtastwert genau an? | ja: 25876 Abtastwerte in fünf ungleichen Stücken gelesen, 5 Klicks, 0 falsche Werte; die Blöcke des Rückrufs waren 3 bis 8167 Abtastwerte groß |
| Addieren sich zwei solche Quellen? | ja: 12000 Abtastwerte, 0 falsch |
| Holt der Mixer voraus? | nein: nach 3000 gelesenen Abtastwerten stand die Quelle bei 3000 |
| Wer führt die Stelle? | **die Quelle selbst.** Setzt sie ihre Stelle um, liegt der nächste Klick auf den Abtastwert dort, wo er soll (100 erwartet, 100 gemessen) |
| Was weiß BASSmix von der Stelle? | `BASS_Mixer_ChannelGetPosition` zählt mit (3000). `BASS_Mixer_ChannelSetPosition` **meldet Erfolg, ändert an der Quelle aber nichts** |

**Mit Gerät, im spielenden Mixer der `BassEngine`** (die Quelle rechnet einen
Sinus, sehr leise; Mixer 44100 Hz, Gerät 48000 Hz):

| Frage | Ergebnis |
|---|---|
| In welchem Thread läuft der Rückruf? | nicht in dem, der den Mixer startet |
| Wie groß sind die Blöcke? | 220 bis 441 Abtastwerte, also 5 bis 10 ms; 105 Rückrufe in einer Sekunde |
| Holt der Mixer, was er spielt? | in 1000 ms 45872 Abtastwerte = 1040 ms Ton |
| Wie lange braucht eine Änderung bis in den Pegel des Mixers? | rund 48 ms (ein Lauf) |

**Folgen für den Bau:**

- Die neue Naht in `IAudioEngine` (Stufe 5) nimmt eine Quelle mit Rückruf.
  `setSourcePositionMs` der Engine wirkt auf sie **nicht** — die Stelle setzt
  der Klangerzeuger selbst; die Tonführung muss das für Loop-Clips wissen
  (Stufe 7).
- Die Quelle wird mit `BASS_MIXER_CHAN_NORAMPIN` eingehängt, sonst blendet
  der Mixer ihren Anfang ein und der erste Schlag verliert seinen Einsatz
  (so im Test; ohne die Marke nicht gemessen).
- Der Rechenkern muss mit jeder Blockgröße zurechtkommen (gesehen: 3 bis
  8167).

**Nicht gemessen:** der Verzug bei gedrosseltem Rechner; mehr als ein Lauf
für die 48 ms; Release-clang (dort nur gebaut, nicht gelaufen).

---

## 6a. Messung aus Stufe 7: der Klangerzeuger gegen die Wanduhr

`test_LoopPlayback.cpp`, Fall „Loop Messung" (S109, Testing-MSVC, das
Ausgabegerät des Rechners, 44100 Hz). Je 33 ms: gerechneter Ton minus
Wanduhr. `LUMIVIZ_LOOP_MEASUREMENT_S=<Sekunden>` misst länger.

| Lauf | Grundabstand | kleinster / größter | größter Schritt | Drift | Proben über 80 ms |
|---|---|---|---|---|---|
| 6 s | −1,1 ms | −6,4 / +3,5 ms | 7,0 ms | −144 ppm | 0 |
| 60 s | −1,0 ms | −7,9 / +3,8 ms | 7,0 ms | −14 ppm | 0 |
| 60 s | −1,1 ms | −7,6 / +3,5 ms | 7,0 ms | −35 ppm | 0 |

Der Abstand ist ruhig und liegt weit unter der Toleranz der Tonführung; bei
14 bis 35 ppm wären 80 ms erst nach rund 40 bis 90 Minuten erreicht (die
144 ppm des kurzen Laufs sind Rauschen der kurzen Strecke). Über die
Tonführung selbst, mit dem Beispiel als Clip: 40 s, kein Nachsetzen.

**Nicht gemessen:** ein Lauf, in dem der Rechner drosselt (in keinem kam der
Messfaden länger als 35 ms nicht dran); ein anderes Ausgabegerät (über Funk
ist die Latenz ein Vielfaches); Release-clang.

---

## 7. Risiken

- **Nachsetzen der Tonführung:** eine Quelle wird nachgesetzt, wenn sie mehr
  als 80 ms von der Uhr abweicht (`AudioRouting::kToleranceMs`). Bei einem Song
  ist das ein Ruck, bei Drums ein Stolperer. Gemessen in Stufe 7 (§6a) und
  entschieden mit T1 a: aus Drift selten; offen bleibt, wie oft es in den
  Schüben vorkommt, in denen der Rechner drosselt. Wäre es zu hören, ist der
  nächste Schritt, nur an einer Durchlauf-Grenze nachzusetzen.
- **Code im Ton-Thread:** der erste in der App. Was das Panel ändert, muss
  ohne Sperre in den Rechenkern gelangen; der Kern darf im Rückruf weder
  Speicher holen noch Dateien lesen.
- **Der Entwicklungsrechner drosselt** (S107, Temperaturschutz): in den
  Einbrüchen kann der Ton aussetzen. Das ist dann kein Befund am Loop —
  zuerst die Taktprobe daneben.
- **Klang des gerechneten Kits:** erst zu beurteilen, wenn es da ist. Seit
  S108 liegt es vor (`asset/loop/README.md`); Patriks Urteil steht aus.
- **Die Summe übersteuert leicht** (S108, an der Hörprobe gerechnet): das
  Beispiel mit sechs Spuren erreicht bei Lautstärke 0,8 des Loops einen
  Betrag von 1,45, bei 0,5 sind es 0,91. Der Kern begrenzt nicht (§4).
  Entschieden mit L6 a: Luft nach oben, Anzeige im Panel.

---

## 8. Changelog

- **0.155.0** (S331, 2027-01-02): Tabelle der 128 Programme mit Querflöte, Shakuhachi und Pfeifenorgel, dazu die Regel für
  Noten außerhalb des Umfangs (38-9).
- **0.154.0** (S326, 2026-12-31): Tabelle der 128 Programme mit den sechs Rohrblattinstrumenten und der
  Umfangsregel (37-9).
- **0.153.0** (S326, 2026-12-31): `.lvloop` Fassung 28 (37-8e, RO24 a, RO25 a): an der Note Staccato 131072, Slap 262144, Flutter tongue 524288,
  Subtone 1048576 und der Triller als elfter Wert der Notenzeile. Sie wirken nur an einem Rohrblatt; eine Note mit *Slap* bindet nicht, nach
  *Staccato* auch nicht. Einzelheiten: [Bericht](../modellierung/rohrblatt-rohr/2026-12-31_S326_app_spielweisen.md).
- **0.152.0** (S323, 2026-12-29): §4r — String Ensemble 1 und 2 gehen im MIDI-Import an die Streichergruppen (36-10c).
- **0.151.0** (S323, 2026-12-29): §4r — der MIDI-Import nimmt für Violin, Viola, Cello und Fiddle die gerechneten Instrumente (36-10b).
- **0.150.0** (S323, 2026-12-29): `violin` heißt `synth_violin`, `strings` heißt `synth_strings` (36-10a, BO41 a, BO43 b); die Klänge sind gleich.
- **0.149.0** (S322, 2026-12-29): `.lvloop` Fassung 27 (36-9d, BO38 a): am Wave-Muster `lead` in Sekunden — so weit liegt der
  Schlag hinter `start` in der Datei; was davor ist, klingt vor dem Anfang des Musters. *Bounce* setzt es bei einem Clip,
  dessen Töne vor dem Schlag beginnen (ein Ensemble), eine neue Datei setzt es auf 0. Im Klangnamen `;lead:<ms>`, ohne Vorlauf
  der Name von vorher. Eine eingefrorene Wellenform trägt den Vorlauf im Block `lvld` ihrer WAV-Datei. Der Export eines Clips
  beginnt auf dem Schlag.
- **0.148.0** (S321, 2026-12-28): `.lvloop` Fassung 26 (36-8e, BO26 a, BO27 a): an der Note die Spielweise des Bogens (Spiccato
  2048, Tremolo 4096, Col legno 8192, Pizzicato 16384; höchstens eine, ohne sie *Arco*) und der gesetzte Strich (ab 32768,
  auf 65536; ohne ihn abwechselnd). Gelesen nur von einem Instrument mit Bogen; im Tonnamen `:n1` bis `:n4`. Planung in
  [Instrumente_IC_Konzept.md](Instrumente_IC_Konzept.md) §6b.
- **0.147.0** (S304, 2026-12-22): `.lvloop` Fassung 25 (31g, RG2 a): das obere Manual (1024) an der Note, gelesen nur von
  einem Instrument mit zwei Manualen (`hasManuals`), im Tonnamen `:o`.
- **0.146.0** (S302, 2026-12-22): §4r — 35f MIDI-Export gebaut (ME1 a bis ME5 a; `loop/MidiSchreiben`, `loop/MidiExport`),
  Una corda im Import auf die Spur, Instrument und Kit über Texte der Spur.
- **0.145.0** (S301, 2026-12-21): §4r — 35e und damit Stufe 35 erledigt; Beispiel `band_demo.mid`.
- **0.144.0** (S301, 2026-12-21): §4r — 35d gebaut (`loop/MidiFenster`).
- **0.143.0** (S300, 2026-12-21): §4r — 35c gebaut (`loop/MidiLoop`), Tabelle der 128 Programme.
- **0.142.0** (S300, 2026-12-21): §4r — Skizze gebilligt (SK-MI1 a), 35b gebaut (`loop/MidiDatei`).
- **0.141.0** (S300, 2026-12-21): §4r neu — MIDI-Dateien importieren (Stufe 35): Messung an 19 Dateien, MI1 a bis MI4 a, Teilplan 35a bis 35e.
- **0.140.0** (S295, 2026-12-20): `.lvloop` Fassung 24 (34m-10h-3, BH1 a): die Artikulation *Soft tongue* (512) an der Note; *Legato* (16), *Slide* (32) und *Soft tongue* binden an einem geblasenen Instrument die Note an die vorige derselben Stimme (nicht nach einer Pause ab einem Schritt, über ein Atemzeichen, nach *Fall* oder *Doit*); die Kette ist ein Ton, höchstens 26 s lang.
- **0.139.0** (S284, 2026-12-18): §4 Datei: `breaths` als Tripel mit Menge (Fassung 23, 34m-10f-8, EA1 a).
- **0.138.0** (S282, 2026-12-17): §4 Datei: `spread` am Instrument-Muster (34m-10f-5, ST1 a, ST1-1 a).
- **0.137.0** (S281, 2026-12-17): §4 Datei: `lungs` am Instrument-Muster (34m-10f-3, LV1 a, FS1-1 a).
- **0.136.0** (S281, 2026-12-17): §4 Datei: `lanes` nennt `lines` (Fassung 21, S280 nachgetragen) und `breaths` (Fassung 22, 34m-10f-2, AZ1 a: Atemzeichen am Muster).
- **0.135.0** (S267, 2026-12-12): §4q — die Tempo-Zeile im Loop-Panel ist gebaut (SPT-5): Kopfzeile der Taktachse, zwei Kanalzeilen hoch (TZ2 a), Wertebereich nach TP1-3 a, Gesten wie die Spuren im Editor, q im Menü *Ramp shape* (TZ1 a).
- **0.134.0** (S265, 2026-12-11): §4q — die Spuren im Instrument-Editor sind gebaut (SPT-2): Vorgabe gestrichelt mit Beschriftung, Linie mit Sprüngen, letzter Wert gepunktet, Shift+Klick, Griff und Strich, Doppelklick-Wertfeld, Rechtsklick löscht, Zeiger, Hinweiszeile `instrumentGestureHint`; Schalter bleiben Stufen (SPT1-1 a). §4 Datei: Fassung 19 (SPT-1).
- **0.133.0** (S265, 2026-12-11): §4q neu — Skizze „Spuren und Tempo“ gebilligt (SK-T1 a): Tempo-Zeile unter dem Lineal, Bedienung jeder Spur, Zeiger; Umfangsfragen offen. Kopf nach Markdown-Spezifikation (harte Umbrüche).
- **0.132.0** (S185, 2026-11-10): §4n LV1 a — kein mitgelieferter Loop über −1 dBFS, Lautstärke der Loops mit Kern aus der gemessenen Tafel `loop_volume.py`, Wächter `Loop Peak LV1 a`.
- **0.131.0** (S171, 2026-11-02): §4p 15m — Handbuch, Sichttest-Liste, Bericht von Bounce im Panel („Wie 15m abgeschlossen ist“); Stufe 15 fertig.
- **0.130.0** (S171, 2026-11-02): §4p ST1 a (Prüfbaustein = echter Baustein Sidechain), ST2 a (Kennung je Kanal, Fassung 17); 15l gebaut („Wie 15l gebaut ist“).
- **0.129.0** (S170, 2026-11-01): §4p BC1 a — WV7 a berichtigt: Nachklang beim Bounce wie Freeze und Export (bis unter −96 dB).
- **0.128.0** (S170, 2026-11-01): §4p 15k-2 erledigt („Wie 15k-2 gebaut ist“): *Bounce to wave clip*, *Bounce again*, *Revert to source*, *source changed*.
- **0.127.0** (S170, 2026-11-01): §4p 15j erledigt („Wie 15j gebaut ist“): *Follow tempo* dehnt auf das Tempo des Loops, `waveTempoFactor`, `;tempo:` im Namen.
- **0.126.0** (S170, 2026-11-01): §4p 15i — Hinweis ohne Gesang im Wave editor; *Detect notes* ersetzt ohne Fund nichts.
- **0.125.0** (S170, 2026-11-01): §4p 15i erledigt („Wie 15i gebaut ist“): die Spur Autotune — Korrektur, *Detect notes* mit Tonart, Spur und Zeile im Wave editor, *Use Voice*.
- **0.124.0** (S170, 2026-11-01): §4p PY2 a — Talregel in Stufe 1 von pYIN (wie librosa), `kPitchVersion` 2, Bericht an vocadito `proben/S170_pyin_vocadito.md`.
- **0.123.0** (S170, 2026-11-01): §4p 15h erledigt („Wie 15h gebaut ist“, „Prüfstein 15h“): TD-PSOLA als *Voice*, Prüfstein an acht gerechneten Stimmen — PSOLA bleibt nach WV6 a; Befund pYIN bei hohen Stimmen (Frage PY2).
- **0.122.0** (S169, 2026-11-01): §4p 15g erledigt („Wie 15g gebaut ist“): pYIN nach Mauch & Dixon 2014, Speicher je Datei, Messfall an vocadito; PY1 a (Vorgabe Mittelwert 0,20).
- **0.121.0** (S169, 2026-11-01): §4p GA1 a — Messfall von 15g an vocadito (Zenodo 5578807, CC BY 4.0), Ablage unter `…\cmake\samples\Gesang\`, Herkunft im Repo unter `docs/modellierung/wave-clips/daten/`.
- **0.120.0** (S169, 2026-11-01): §4p 15f erledigt („Wie 15f gebaut ist“): External Signalsmith Stretch, Schnittstelle `TimeStretcher`, die Spur Pitch wirkt und steht im Wave editor.
- **0.119.0** (S169, 2026-11-01): §4p LD1 a — Leuchte je Schlag, bei *Nothing* stilles Einzählen, Stop auf das Taktende, Trim silence nur hinten; „Wie 15k-1 gebaut ist“ nachgeführt.
- **0.118.0** (S169, 2026-11-01): §4p MH2 a — *Nothing — record right away* als Vorgabe (frei wie ein Sample, auf ganze Takte); „Wie 15k-1 gebaut ist“ nachgeführt; LD1 (Leuchte je Takt) offen.
- **0.117.0** (S169, 2026-11-01): §4p MH1 a — *Play while recording* (Loop and click, Click only, Nothing) mit Hinweis auf Kopfhörer statt *Click while recording*; „Wie 15k-1 gebaut ist“ nachgeführt (`cutFrom`, stille Fassung bis 600 s).
- **0.116.0** (S169, 2026-11-01): §4p 15k-1 erledigt („Wie 15k-1 gebaut ist“): Uhr der Aufnahme, *Measure latency*, *Record wave clip...* und *Record...* im Wave editor; ein Take bleibt ohne Blende und Normalize (von Claude gesetzt).
- **0.115.0** (S169, 2026-11-01): §4p 15e erledigt („Wie 15e gebaut ist“): *New wave clip...*, die Welle am Clip, der Wave editor im Panel, Publish.
- **0.114.0** (S169, 2026-11-01): §4p 15d erledigt („Wie 15d gebaut ist“): das Fenster Wave editor.
- **0.113.0** (S169, 2026-11-01): §4p 15c erledigt („Wie 15c gebaut ist“): der Klang eines Wave-Musters `wave:<werte>|<datei>` statt `wave:<abdruck>` (von Claude gesetzt, Grund dort), Rechenkern, Tonauftrag, Freeze-Abdruck.
- **0.112.0** (S169, 2026-11-01): §4p Vorgabe Patrik zu 15k — die Aufnahme berücksichtigt einen späteren Live-Loop-Modus; WV10 a (Zielbild: Ton und Noten, Overdub, Taktgrenze, Latenzausgleich); WV10-1 a (15k baut die Aufnahme an der Wiedergabe, *Measure latency*, Aufnahme bei laufendem Loop auf Taktgrenzen); 15b erledigt („Wie 15b gebaut ist“, `.lvloop` Fassung 16).
- **0.111.0** (S168, 2026-11-01): §4p 15a erledigt; SK15-1 a (Skizze der Wave-Clips als Beschreibung), WV8 a (vorab gerechnet), WV9 a (Autotune nur als Spur); „Was festliegt“ (Modell, Fassung 16, Grenzen), Teilplan 15b–15m, Abgleich mit Q1–Q10.
- **0.110.0** (S168, 2026-10-31): §4p NEU Wave-Clips (Stufe 15): Quellen, Entscheide WV1 a, WV1-1 a, WV2 a–WV7 a, RS1 a, RS1-1 a; Recherche unter `modellierung/wave-clips/`; Stufentabelle Zeile 15.
- **0.109.0** (S167, 2026-10-30): §4o NEU Muster, Clips und Spuren als Dateien (Stufe 33): `.lvpattern`, `.lvclip`, `.lvtrack`; Entscheide PE1, PE1-1 a, PE2 a, PE3 b, LC1 a; Teilschritte 33a–33f.
- **0.108.0** (S158, 2026-10-28): §4n Befund zum langsamen Creator beim Flügel (gemessen); CR1 a (der Creator misst auf einem Thread, gemerkt, wie IP1 a); CR1 gebaut; `kLevelRate` in `loop/Level.hpp`.
- **0.107.0** (S149, 2026-10-24): §4n Befund zum langsamen Öffnen des Fensters *Instruments* (Pegelmessung auf dem Thread der Oberfläche); IP1 a (im Hintergrund messen, gemerkt unter Abdruck und Klangfassung); IP1 gebaut.
- **0.106.0** (S144, 2026-10-22): §3.2 der Audio-Clip im Loop kommt nach der Hammer-Saite (Patrik).
- **0.105.0** (S144, 2026-10-22): §4 Datei — `.lvloop` Fassung 13 mit `channels[].clips[].frozen` (Stufe 30f-1, Spielweisen_Konzept FV2 a).
- **0.104.0** (S143, 2026-10-22): Dateiformat `volume` — wirkt nach den Effekten und Fadern (Spielweisen_Konzept WX5 a).
- **0.103.0** (S142, 2026-10-21): §3.2 Audio-Clip im Loop als Stufe 31 vorgemerkt (Patrik; Spielweisen_Konzept §4.4).
- **0.102.0** (S140, 2026-10-20): `.lvinst` Fassung 15 — `strings.tremoloDown`, `strings.tremoloUp` (der Vibratohebel, Halbtöne, immer; Spielweisen_Konzept SK11 a, Stufe 28c-2a).
- **0.101.0** (S140, 2026-10-20): §4f `.lvinst` Fassung 14 mit `pitchRange` je Schicht (Stufe 28c-1b).
- **0.100.0** (S140, 2026-10-20): §4 Datei — `.lvloop` Fassung 12 mit `patterns[].lanes` und `channels[].clips[].expression` (Stufe 28a, Spielweisen_Konzept §3).
- **0.99.0** (S139, 2026-10-20): §4n Stufe 27g — Hörprobe Titanium vorher und nachher, Sichttest-Liste; Stufe 27 gebaut bis auf den vollen Lauf.
- **0.98.0** (S139, 2026-10-20): §4n LL14 a; Stufe 27f gebaut — Match level im Creator, Rückfrage beim Speichern, Marke im Fenster Instruments.
- **0.97.0** (S139, 2026-10-20): §4n LL13 a; Stufe 27e-3 gebaut — der Begrenzer am Ausgang des Loop-Panels.
- **0.96.0** (S139, 2026-10-20): §4n LL12 a; Stufe 27e-2 gebaut — der Fader im Kopf jedes Kanals.
- **0.95.0** (S139, 2026-10-20): §4n LL9 a bis LL11 a; Stufe 27d gebaut — Drum-Probe, die Kits auf dem Drum-Anker (−21,89 LUFS, 8,5 LU unter dem Bezug der Instrumente), drei Rollen gekappt.
- **0.94.0** (S139, 2026-10-20): §4n Stufe 27c gebaut — Instrumente auf dem Bezug (`instrument_levels.py`), Loops nachgezogen, `.lvinst` Fassung 13.
- **0.93.0** (S139, 2026-10-20): §4n LL6 a bis LL8 a (Volume bis +24 dB, Begrenzer am Ausgang, der Fader zuerst), Befunde zu Spitzen und Nachziehen; Stufe 27e-1 gebaut (Fader je Kanal, `.lvloop` Fassung 11).
- **0.92.0** (S139, 2026-10-20): §4n Stufe 27b gebaut (`loop/Pegel`, `test_LoopPegel`), gemessen: 29 Instrumente bräuchten Volume über 1, die Abstände der Kit-Rollen nach R128 bestätigen `ZIEL_DB` nicht.
- **0.91.0** (S139, 2026-10-20): §4n Stufe 27a gebaut — die Messung unter `audio/Lautheit`, Momentary- und Short-term-Maximum.
- **0.90.0** (S139, 2026-10-20): §4n Lautstärke im Loop — Befund (Messung Titanium und aller Instrumente, 21 LU Streuung), LL1 a bis LL5 a; Stufe 27 in §5.
- **0.89.0** (S139, 2026-10-20): §3.2 Audio-Clip als dritte Art im Loop-Panel mit Autotune-Spur (Erinnerung Patrik), Bezug zur Spur Pitch aus `Spielweisen_Konzept.md` SF3 a.
- **0.88.0** (S135, 2026-10-18): Entscheid **E-Z1 a** — Zoom in Instrument- und
  Drum-Editor mit den Gesten der Zeitachse und *Fit* („Zoom in den Editoren“).
- **0.87.0** (S130, 2026-10-16): Entscheid **W8-2 a** — liegt ein Muster im Loop
  zugleich in mehreren Kanälen, zeigt der Editor jede Stelle, voll die des
  zuletzt begonnenen Clips (`Loop::positionsInPattern`).
- **0.86.0** (S130, 2026-10-16): Sichttest 11 W8, Entscheid **W8 a** — spielt
  der Composer denselben Loop mehrfach, bekommt jede Stelle eine Marke, die
  leiseren Clips blasser („Die Marke läuft mit“).
- **0.85.0** (S129, 2026-10-16): 7e W1 a, W2 a entschieden und gebaut —
  die Tests über alle mitgelieferten Loops lesen die Liste aus
  `asset/Asset.cmake`, Arbeitsdateien unter `asset/loop` prüfen sie nicht mehr.
- **0.84.0** (S128, 2026-10-16): 7d N1 b entschieden und gebaut — der
  Loop hängt nicht mehr am Composer (`loop/ComposerAbfragen`,
  `UI/widgets/Farbreihen`). Der Loop-Kleinkram ist damit abgeschlossen.
- **0.83.0** (S128, 2026-10-16): 7c C2 und C2-G entschieden und gebaut —
  die Instrumente Cowbell und Clave aus den Aufnahmen, zwei Kits mehr.
- **0.82.0** (S128, 2026-10-16): 7c C1 entschieden und gebaut — Cowbell
  (OLPC) und Clave (ESMUC, CC0) als mitgelieferte Samples.
- **0.81.0** (S127, 2026-10-15): 7b entschieden (mit Skizze) und gebaut —
  Kanäle im Panel Loop und Spuren im Drum-Editor umsortieren.
- **0.80.0** (S127, 2026-10-15): Kleinkram 5 erledigt (Debug-MSVC, voller
  Lauf unter clang); 7a entschieden und gebaut — das Panel Loop meldet beim
  Play des ganzen Loops ihn als laufenden Song.
- **0.79.0** (S127, 2026-10-15): Loop-Kleinkram 3b, 4 und 6 erledigt —
  Ziehen ins Composer-Panel und Effekte im Composer getestet, Effektlast
  gemessen (32 Clips gut 5 % eines Kerns), `mixerRemoveSource` in der Doku
  von BASS nachgesehen (kein Warten zugesagt, LumiViz braucht es nicht).
- **0.78.0** (S127, 2026-10-15): NEU „Die Marke läuft mit“ — Entscheide W1 a
  (mit der Kaskade vom Panel), W2 a, W3 a, gebaut; Haken Scroll with playhead.
- **0.77.0** (S124, 2026-10-14): §4m — E1 a: der Schalter der Effekte je
  Clip, Play pattern mit den Effekten des Bezugsclips, FX und Effects on;
  `.lvloop` Fassung 7.
- **0.76.0** (S124, 2026-10-14): §4m NEU — Muster ab 1 Takt (B1 a),
  Repeat when lengthening (B2 a), die Kopie trägt den Zeitraum des Rahmens
  (B3 a), Springen im Lineal und in den Editoren mit zwei Marken (B4 b);
  `.lvloop` Fassung 6; §5 Stufe 22.
- **0.75.0** (S124, 2026-10-14): §5 — Stufe 21e gemacht (Icon, Handbuch,
  Sichttest, voller Lauf); Stufe 21 fertig.
- **0.74.0** (S124, 2026-10-14): §4l — K10 a (zwei Haken beim Kitwechsel)
  und K11 a (* statt Durchstreichung) entschieden und gebaut.
- **0.73.0** (S124, 2026-10-14): §4l — Stufe 21d gebaut, Entscheide D1 a
  bis D6 a („Die Entscheide zu 21d", „Wie 21d gebaut ist"); D3 a und D5 a
  sind durch D6 a ersetzt.
- **0.72.0** (S124, 2026-10-14): §4l — Stufe 21c gebaut: das Fenster Kits
  („Wie 21c gebaut ist"), die Auswahl Sound als gemeinsames Bauteil.
- **0.71.0** (S123, 2026-10-14): §4l NEU — mitgelieferte Samples `lib:`
  (Entscheide 1 a, 2 a) gebaut; Kits (3 a) mit der gezeigten Skizze als
  Beschreibung, offen.
- **0.70.0** (S120, 2026-10-13): §5 — Stufe 18 gebaut: Pan je Schicht und
  acht Schichten je Instrument, `.lvinst` Fassung 8. Die Stufe kommt aus
  `Shape_Konzept.md` (Klang aus einer Form), dort stehen auch die Stufen 19
  und 20. Wo dieses Dokument weiter oben von höchstens vier Schichten und von
  Fassung 7 spricht, gilt der Stand vor Stufe 18.
- **0.69.0** (S119, 2026-10-13): §4j — Abweichung im Kasten der Zeile Signal
  path (Clip effects, mehrere Clips): „≠", die bernsteinfarben getönte
  Fläche, der Tooltip mit den Reglern (Befund Patrik zu X5, Entscheid X5 a;
  die Fläche statt des Rands nach seinem Vorschlag)
- **0.68.0** (S119, 2026-10-13): §4k — **Stufe 17c gemacht, Stufe 17
  fertig:** Handbuch, Liste 10, voller Lauf; §5 Stufe 17
- **0.67.0** (S119, 2026-10-13): §4k — **Stufe 17b gebaut:** Edit... im
  Creator, Sample start und Schleife rücken mit, die Grenze von 30 Sekunden;
  §5 Stufe 17
- **0.66.0** (S119, 2026-10-13): §4k — Baustufen freigegeben (B2 a);
  **Stufe 17a gebaut:** das Fenster öffnet ein bestehendes Sample, Save und
  Save as..., geblendet wird nur, wo geschnitten ist; die Folge für den
  Drum-Editor; §5 Stufe 17
- **0.65.0** (S119, 2026-10-13): **§4k neu** — ein Sample bearbeiten (Edit...
  im Creator): Entscheide Patrik M1 a, M2 b, M2b a, M3 a, M4 a, die gebilligte
  Skizze als Beschreibung, Baustufen 17a bis 17c vorgelegt; §5 Stufe 17;
  nichts gebaut
- **0.64.0** (S118, 2026-10-13): §4j — **Stufe 16e gebaut, Stufe 16 fertig:**
  Kick mit Drive hinter der Envelope, Clap mit Hochpass und Bandpass, die
  Tabelle aus 11f mit den neuen Zahlen daneben; §4h Verweis; §5 Stufe 16
- **0.63.0** (S118, 2026-10-13): §4j — Entscheid Patrik K5 a (mehrere Clips
  mit verschiedenen Reihen: einen zeigen, die mit derselben Folge
  mitstellen), die Skizze als Beschreibung; **Stufe 16d gebaut:** das Fenster
  Clip effects mit der Zeile Signal path, Filter als vierter Baustein,
  Showing und Use this path for all; §5 Stufe 16
- **0.62.0** (S118, 2026-10-13): §4j — Skizze des Creators gebilligt
  (Entscheid Patrik S1 a); **Stufe 16c gebaut:** die Zeile Signal path im
  Creator (`SignalPath`), die Regler folgen dem gewählten Kasten, Add, Move,
  Remove, Ziehen; die Gruppen Envelope und Filter entfallen; §5 Stufe 16
- **0.61.0** (S118, 2026-10-13): §4j — **Stufe 16b gebaut:** der
  Klangerzeuger rechnet die Reihe an Schicht und Clip, der Filter am Clip in
  Hertz; Beleg an 199 festgehaltenen Einträgen, Bit für Bit gleich unter
  beiden Compilern; die Messung der Last; §5 Stufe 16
- **0.60.0** (S118, 2026-10-13): §4j — Baustufen freigegeben (Entscheid
  Patrik B1 a); **Stufe 16a gebaut:** die Reihe von Bausteinen im Modell von
  Schicht und Clip, `.lvinst` Fassung 7, `.lvloop` Fassung 5, der Übergang
  bis 16b bis 16d; §5 Stufe 16
- **0.59.0** (S117, 2026-10-13): neu §4j **Signal path** — Filter und Effekte
  als Reihe von Bausteinen: Befund zum Unterbau der Effect Chain, die zwei
  Skizzen als Beschreibung, Entscheide K1 a bis K4 a, die Baustufen 16a bis
  16e (vorgelegt, nicht freigegeben), offen K5; §5 Stufe 16
- **0.58.0** (S117, 2026-10-12): §4h — **Stufe 11f gebaut:** sechs gerechnete
  Drum-Instrumente unter Drums, für die Note C2, gegen das Kit gemessen (die
  Tabelle), leiser als das Kit; nicht gehört
- **0.57.0** (S117, 2026-10-12): §4h — **Load instrument...** fragt, ob die
  Datei zu den eigenen kopiert wird oder am Ort bleibt (E3 a); die drei
  losen Dateien liegen unter `instruments` (E2 a)
- **0.56.0** (S117, 2026-10-12): §4h GEÄNDERT — **Save as...** im Creator
  fragt nur nach dem Namen und schreibt nach `instruments` (E1 a); ein
  mitgeliefertes Instrument wird nie überschrieben, der Dialog sagt es
  (E1b c); der Schalter „Replace the built-in one" ist nicht mehr vorgemerkt

- **0.55.0** (S116, 2026-10-12): im Creator **Repeat note** mit der Auswahl
  every 1 / 2 / 4 / 8 / 16 beats — der angeklickte Ton spielt immer wieder
  und darf bis zum nächsten klingen, die Taste ist dabei hervorgehoben
  (Wunsch Patrik, §4h).

- **0.54.1** (S116, 2026-10-12): Befund Patrik behoben — der Creator wuchs
  mit jeder aufgeklappten Gruppe über den Bildschirm; die Regler der Schicht
  stehen jetzt in einem Feld, das rollt (§4h).

- **0.54.0** (S116, 2026-10-12): Stufe 11e gebaut — der Filter mit Type
  (Low-pass, High-pass, Band-pass) und Resonance (Skizze gebilligt; Entscheid
  H1 b), `.lvinst` Fassung 6; im Creator lassen sich die Gruppen ein- und
  ausklappen (Wunsch Patrik); Hörproben lokal (§4h).

- **0.53.0** (S116, 2026-10-12): Stufe 11d gebaut — die Schwingung Noise,
  Pitch sweep und Sweep time (Skizze gebilligt; Entscheide N1: beide
  Richtungen, N2 a: auch für Sample), `.lvinst` Fassung 5; Hörproben lokal
  (§4h).

- **0.52.0** (S116, 2026-10-12): 11c Schritt 3 gebaut, 11c damit gebaut —
  Edit sound... im Menü der Spur (aus Kit-Klang, Sample oder Datei wird ein
  Instrument der Art Drums mit einer Sample-Schicht; nichts ändert sich vor
  Save; danach Note auf dem Root note, Length so lang wie die Aufnahme); das
  Fenster Instruments stellt sich aus einer Drum-Spur auf Drums — zu sehen
  erst mit 11f (§4h).

- **0.51.0** (S116, 2026-10-12): 11c Schritt 2 gebaut — die Klangliste im
  Drum-Editor (Kit, My samples, Instrument..., Sample file..., Record
  sample...) und der Knopf „…" mit Note, Length, Play, Browse..., Edit
  instrument...; die Frage aus S2 a steht einmal für Creator und Drum-Editor;
  davor: im Fenster Instruments der Knopf „★" und „★ Favorites" (§4h).

- **0.50.0** (S115, 2026-10-12): 11c Schritt 1 gebaut — die Spur mit drei
  Arten von Klang (Kit, eigenes Sample, Instrument mit Note und Length),
  `.lvloop` Fassung 4, `kit:` in der Sample-Schicht, die Art Drums; GEÄNDERT:
  eine Sample-Schicht spielt die Aufnahme in ihrer Lautstärke; vorgemerkt:
  Filter und Effekte als Kette (§4h).

- **0.49.0** (S115, 2026-10-12): Entscheid K3 a (Art „Drums"), die Skizze
  der Klangliste gebilligt; vorgemerkt: zweiter Filter je Schicht, Drive
  hinter der Hüllkurve, eine Schwingung aus sechs Rechtecken (§4h).

- **0.48.0** (S115, 2026-10-12): Entscheide K1 a (Drum-Spur mit drei
  Quellen und Edit sound..., dazu 11d, 11e, 11f) und K2 a (Note und Length in
  Millisekunden); Rechenversuch, ob das Kit im Creator baubar ist — Tom und
  Snare ja, für Kick, Clap und Hi-Hats fehlt je ein weiterer Baustein (§4h).
  Nichts gebaut.

- **0.47.0** (S115, 2026-10-12): 11b Schritt 3 gebaut — Record... im
  Creator öffnet das Fenster „Record sample", Save and use setzt die Aufnahme
  in die Sample-Schicht; 11b ist gebaut; voller Testlauf 1128 / 1128 (§4h).

- **0.46.0** (S115, 2026-10-12): 11b Schritt 2 gebaut — das Fenster
  „Record sample" (`loop/AufnahmeFenster`): aufnehmen, zuschneiden, Play mit
  Repeat, Save and use; noch öffnet es niemand (§4h).

- **0.45.0** (S115, 2026-10-12): 11b Schritt 1 gebaut — die Aufnahme in
  `IAudioEngine` und `BassEngine`, neu `loop/Aufnahme` (Stille an den
  Rändern, ausschneiden, Normalize, WAV, speichern unter den eigenen
  Samples) (§4h).

- **0.44.0** (S115, 2026-10-12): Beleg vor 11b — BASS nimmt neben der
  laufenden Engine auf, 48000 Hz Stereo float, Blöcke von 100 ms; drei
  Eingänge, darunter der Mitschnitt der Ausgabe (§4h).

- **0.43.0** (S115, 2026-10-12): 11a Schritt 3 gebaut — Detect (neu
  `loop/Grundton`) und Reference tone; 11a ist damit gebaut (§4h).

- **0.42.0** (S115, 2026-10-12): 11a Schritt 2 gebaut — der Creator mit
  Waveform: Sample, File..., der Frage aus S2 a, Root note, Fine tune,
  Sample start, Sustain loop und dem Bild der Aufnahme (§4h).

- **0.41.0** (S115, 2026-10-12): 11a Schritt 1 gebaut — der Kern ohne
  Fenster: `loop/Sample`, Sample als Schicht im Rechnen eines Tons, `.lvinst`
  Fassung 4, Bereich „Samples" im Export; Skizze „Record sample" gebilligt,
  der Teil zum Drum-Editor offen (§4h).

- **0.40.0** (S115, 2026-10-12): Stufe 11 — Skizze des Creators mit einer
  Sample-Schicht gebilligt und beschrieben, Entscheide S1 a (Ordner
  `samples`, `user:<name>`) und S2 a (File... fragt: kopieren oder am Ort
  lassen); Idee „Record sample" mit gezeigter Skizze notiert (§4h). Nichts
  gebaut.

- **0.39.0** (S115, 2026-10-12): Befund aus dem Programm (P5) und Entscheid
  Z1 a — Ctrl+Z und Ctrl+Y gelten im Fenster „Instruments" selbst (§4h).

- **0.38.0** (S114, 2026-10-12): 14c gebaut — das Fenster „Instruments" und
  Browse... im Instrument-Editor (§4h); voller Testlauf 1105 / 1105; Stufe 14
  ist gebaut.

- **0.37.0** (S114, 2026-10-12): 14b gebaut — im Creator die Zeile Type,
  Genres, Description und Save als eigene Kopie in den Benutzerordner (§4h).

- **0.36.0** (S114, 2026-10-12): Entscheid P2 a (eigene Instrumente als
  `user:<name>` im Benutzerordner, nichts wird verdrängt; ein Schalter dafür
  vorgemerkt); 14a gebaut — Fassung 3 der `.lvinst` mit Art, Genres und
  Beschreibung, die 49 Dateien über `instrument_catalog.py` angehoben, eigene
  Instrumente im Modell (§4h).

- **0.35.0** (S114, 2026-10-12): §4h — die Skizze zur Palette der
  Instrumente (Stufe 14) gebilligt und als Beschreibung eingetragen;
  Entscheid F3 b (Art, Genres, Beschreibung in der `.lvinst`, Fassung 3);
  Entscheid D1 b: Stufe 14 wartet auf die Datenablage
  (`core-services/Datenablage_Konzept.md`). Nichts davon gebaut.

- **0.34.0** (S113, 2026-10-11): 13d — der Haken „Right-click deletes" in
  Drum- und Instrument-Editor (Wunsch Patrik; im Instrument-Editor löscht der
  Rechtsklick nur noch mit ihm); Benutzerhandbuch und Sichttest-Liste
  nachgezogen, voller Testlauf; Stufe 13 ist gebaut.

- **0.33.0** (S113, 2026-10-11): 13c gebaut — Mehrfachauswahl, Kopieren,
  Einfügen, Ziehen als Gruppe, Versetzen und Drehen im Instrument-Editor
  (§4i).

- **0.32.0** (S113, 2026-10-11): 13b gebaut — Mehrfachauswahl, Kopieren,
  Einfügen, Versetzen und Drehen im Drum-Editor (§4i).

- **0.31.0** (S113, 2026-10-11): Entscheide V2 a (nur die markierten
  Schritte zählen) und V3 a (Pfeiltasten halten am Rand an), dazu das Drehen
  im Kreis mit Alt+Pfeil (Wunsch Patrik); 13a gebaut — die Regeln der
  Mehrfachauswahl als reine Funktionen (§4i).

- **0.30.0** (S113, 2026-10-11): Patrik hat F0 bis F4 der Liste 10 geprüft
  („alle ok", §5 Stufe 12). Die gebilligte Skizze für Stufe 13 —
  Mehrfachauswahl, Kopieren und Einfügen in Drum- und Instrument-Editor
  (§4i neu); Entscheid V1 a (Einfügen im Drum-Editor ersetzt), b verworfen.

- **0.29.0** (S113, 2026-10-11): 12e — Benutzerhandbuch und Sichttest-Liste
  nachgezogen, voller Testlauf; Stufe 12 ist gebaut.

- **0.28.0** (S113, 2026-10-11): 12d gebaut — das Fenster „Clip effects"
  und Effects... im Menü des Clips (§4g).

- **0.27.0** (S113, 2026-10-11): 12c gebaut — mehrere Clips markieren
  (Ctrl+Klick, Rahmen, Ctrl+A), als Gruppe ziehen, kopieren und löschen, die
  Marke fx (§4g).

- **0.26.0** (S113, 2026-10-11): 12b Teil 2 gebaut — Busse im Rechenkern,
  die Ketten im Klangerzeuger (§4g): Clips mit Effekten sind zu hören;
  Beispiel `asset/loop/effects_demo.lvloop`.

- **0.25.0** (S113, 2026-10-11): Entscheid G1 b (die Effekte rechnen im
  Ton-Thread mit, mit einer Regel für den Sprung), a und c verworfen; 12b
  Teil 1 gebaut — die Rechenbausteine Verzerrer, Echo, Hall und die Messung
  ihrer Last (§4g).

- **0.24.0** (S113, 2026-10-11): Entscheid F2 a (Feld `effects` am Clip,
  Fassung 3 der `.lvloop`), b verworfen; Stufe 12a gebaut — die Effekte im
  Modell und in der Datei (§4), Grenzen und Vorgaben von mir gesetzt; Stufe
  12 in 12a bis 12e geteilt.

- **0.23.0** (S113, 2026-10-11): Entscheid E2 b — jeder Clip trägt eigene
  Effekte (Reverb, Echo, Distortion), a und die Fassungen je Muster und je
  Kanal verworfen; die gebilligte Skizze für Stufe 12 (§4g neu). Entscheid
  P1 a — Palettenfenster für Instrumente, mit Genre. Autotune zurückgestellt
  bis zu den Wave-Clips (§3.2). Vorgemerkt in §4h neu: Samples als Schicht
  mit Root note und Detect, Multisamples, Mehrfachauswahl in den Editoren.
  Stufen 11 und 12 neu gefasst, 13 bis 15 dazu. Nichts gebaut.

- **0.22.0** (S111, 2026-10-11): neunzehn Beispiel-Loops nach Genre unter
  `asset/loop/genres` und neunzehn Instrumente dazu (Wunsch Patrik),
  erzeugt von `asset/loop/make_genres.py`, beschrieben in
  `asset/loop/README.md`; am Programm war dafür nichts zu ändern. Der Blues
  nutzt drei Schritte je Schlag, der Walzer drei Schläge je Takt.
- **0.21.1** (S111, 2026-10-11): Drum-Editor (§4d) — Befund Patrik: bei
  einem Muster ohne Spuren und hohem Fenster standen Kopf, Raster-Zeile und
  Spuren weit auseinander. Die Luft bleibt jetzt unten; ein leeres Muster
  zeigt den Hinweis „This pattern has no tracks yet — Add track creates one."
- **0.21.0** (S111, 2026-10-11): Entscheid F1 a (Fassung 2 der `.lvinst`
  mit der Liste `layers`), b und c verworfen; Stufe 10c gebaut — Schichten
  in Modell, Datei, Rechnen und Creator, Drive (§4f); sechzehn Instrumente
  aus Schichten, fünf Beispiel-Loops.
- **0.20.0** (S111, 2026-10-11): die gebilligte Skizze für Stufe 10c —
  Instrumente aus Schichten (§4f); Entscheid E1 a (Verzerrer im Instrument,
  Hall und Echo am Muster), b und c verworfen; Stufen 10c und 12.
- **0.19.0** (S110, 2026-10-11): Stufe 10b gebaut — der Instrument-Creator,
  Edit instrument..., Load instrument... (§4f).
- **0.18.0** (S110, 2026-10-11): Entscheid I3 a (auch die mitgelieferten
  Instrumente sind Dateien); Stufe 10 geteilt, 10a gebaut — das Format
  `.lvinst` (§4f), `asset/loop/instruments`; sieben Instrumente für House
  und das Beispiel `house_demo.lvloop`.
- **0.17.0** (S110, 2026-10-11): Entscheid I2 b (ein eigenes Instrument ist
  eine eigene Datei `.lvinst`, wie die Klänge des Kits); die gebilligte Skizze des
  Instrument-Creators in §4f; Instrument-Editor nachgebessert (Griff,
  Mauszeiger, Hinweis bei stummen Tasten).
- **0.16.0** (S110, 2026-10-11): Stufe 9b gebaut — der Instrument-Editor,
  New instrument clip, Anspielen einer Taste (§4f).
- **0.15.0** (S110, 2026-10-11): Stufe 9 geteilt, 9a gebaut — §4f neu: die
  gebilligte Skizze des Instrument-Editors (sechs Oktaven), Noten in Modell
  und Datei, sieben gerechnete Instrumente, Noten im Rechenkern.
- **0.14.0** (S110, 2026-10-11): Entscheid I1 c — Instrumente gerechnet
  oder aus Samples, zuerst gerechnet; Stufen 10 (Instrument-Creator) und 11
  (Samples) dazu; drei Aktionen der Sichttest-Steuerung für das Panel Loop.
- **0.13.0** (S110, 2026-10-11): das Loop-Panel fragt beim Beenden der App
  nach Ungespeichertem (§4c); die Rückfrage überall Save / Discard / Cancel.
- **0.12.0** (S109, 2026-10-11): Stufe 8 — Benutzerhandbuch, `Audio_System.md`,
  Vorlage und Liste für den Sichttest.
- **0.11.0** (S109, 2026-10-11): Stufe 7 gebaut — der Loop als Clip im
  Composer (§4e neu), Messung §6a; Entscheide T1 a (an der Uhr wie ein Song)
  und T2 (zählt als laufender Song, Tags in der `.lvloop`); L7 a umgesetzt.
- **0.10.0** (S109, 2026-10-11): Stufe 6c gebaut — der Audio Browser zeigt
  `.lvloop`, der Doppelklick lädt ins Loop-Panel.
- **0.9.0** (S109, 2026-10-11): Stufe 6b gebaut — der Drum-Editor (§4d
  neu): Schritt-Raster, Spuren, Raster des Loops, Play pattern, Peak.
- **0.8.0** (S109, 2026-10-11): Stufe 6a gebaut — das Loop-Panel als
  Arrangement (§4c neu): Taktachse, Regeln des Arrangements, Datei-Zeile,
  BPM, Undo.
- **0.7.0** (S109, 2026-10-11): Entscheid W1 b — Loop-Panel und Composer
  teilen sich die Achse (`lumi::ui::Axis`); W1 a und c verworfen (§3.1);
  Stufe 6a, Schritt 1 gebaut.
- **0.6.0** (S108, 2026-10-11): das Zielbild neu gefasst (Patrik): der Loop
  ist ein Arrangement in Takten — Kanäle mit Clips, Editoren als eigene
  Fenster, später Instrument-Clips; L3 neu, L8 a; §1 und §4 neu, Datei in
  Fassung 2; Stufe 6 geteilt, Stufe 9 dazu; Audio Browser als Wunsch.
- **0.5.0** (S108, 2026-10-10): Entscheid L7 a; Stufe 5b gebaut (§4b):
  Spieler mit Rangfolge, Visuals lesen vom Loop, erstes Panel.
- **0.4.0** (S108, 2026-10-10): Entscheid L6 a (Luft nach oben, Vorgabe
  0,5); Stufe 5 geteilt, 5a gebaut (§4a); „das Kit ist klein" als offener
  Punkt.
- **0.3.0** (S108, 2026-10-10): Stufe 4 (Kit und Beispiel unter
  `asset/loop`) eingetragen; Risiko „die Summe übersteuert" mit Zahlen.
- **0.2.0** (S108, 2026-10-10): Stufe 2 (Beleg, §6) und Stufe 3 (Kern, §4)
  eingetragen; §4 von der Skizze zum gebauten Format.
- **0.1.0** (S108, 2026-10-10): angelegt — Ziel, Bestand, Entscheide L1 bis
  L5, Skizze der Datei, Stufen, Risiken.
