# Mitschwingen des Flügels: gebaut je Pedalfenster (31e-2)

> **Datum:** 2026-12-21 (S302, Agent, Opus 5.5)  
> **Auftrag:** Stufe 31e-2 nach UF8 a, UF9 a, MS1 a, MS2 a (`docs/audio/Spielweisen_Konzept.md` §4.1)  
> **Grundlage:** [Messung 31e-1](2026-12-21_S302_mitschwingen_messung.md), Prototyp `2026-12-21_S302_mitschwingen_probe.cpp`  
> **Messfall:** `test_LoopMitschwingen.cpp` „31e-2 Messfall“ (`LUMIVIZ_MITSCHWINGEN_MESSUNG=<datei.md>`), Release-clang, 4 Threads  
> **Status:** gebaut, Tests grün; die drei Fragen unten entschieden (Patrik S302: MS1-1 a, MS1-2 a, MS1-3 a — Fensterende 80 dB gebaut, Guilmant −1,054 und Prélude Nr. 15 −1,050 dBFS)

## Ergebnis

- **Der Klang ist exakt in Fenstern.** Die Summe der Fensterklänge trifft die Rechnung am Stück auf −110 dB (Kern) und
  −111 dB (App, über Namen, Tonspeicher und Umsetzer bei 48 kHz). Im ganzen Nocturne-Lauf trifft sie die Rechnung in einem Zug
  auf −98 dB.
- **Der Pegel trifft den Prototyp:** an vier Noten mit Pedal −8,12 dB gegen −8,1 dB des Prototyps; über die ganze Nocturne
  Op. 9 Nr. 2 liegt das Mitschwingen −6,7 dB unter den Tönen (Prototyp, erste 30 s: −7,5 dB).
- **Befund: das Mitschwingen ist zum großen Teil gegenphasig zum Ton.** Ton und Mitschwingen zusammen haben über die Nocturne
  dieselbe Energie wie der Ton allein (−0,01 dB), obwohl das Mitschwingen allein −6,7 dB hat. Die Saite nimmt am Steg Energie auf;
  ohne Rückwirkung (UF8 a) bremst sie den Ton nicht, ihr Druck steht seinem aber entgegen. Hörbar wird es als Änderung von Farbe
  und Nachklang, kaum als Pegel. Für den Hörtest nach MS2 a wichtig: „−7,5 dB“ ist kein Lautheitszuwachs.
- **Die Ersparnis je Fenster ist kleiner als in MS1 a geschätzt.** Ein Fenster klingt weit über sein Ende hinaus (die Saiten unter
  dem nächsten Pedal, die Saiten ohne Dämpfer); jedes rechnet diesen Nachklang für sich. Die Kriterien von UF9 a für eine
  Rückfrage greifen: erstes Fenster nach 1,3–1,4 s, der Tonspeicher über 1 GB (siehe *Fragen*).

## Was gebaut ist

**Kern ohne Qt** (`InstrumentModels/hammer/Mitschwingen.hpp`, `.cpp`): `Mitschwingen` rechnet wie `Modell::rechne` des Prototyps
(Bank, Zambon & Fontana 2010, einseitig nach UF8 a), bei 6 kHz bis 2 kHz, mit der Kopplung nach MS2 a (je Teilton höchstens der
ganze Verlust der ersten Stufe; die Kopplung je Teilton steht für UF8 b in `kopplung()` bereit). Gegen den Prototyp geändert:

- Die Dämpfer wechseln auf den Takt genau (Prototyp: im Raster von 128 Takten = 21 ms).
- Der Körper einer Taste rechnet nach ihrer letzten Kraft bis −120 dB (`koerperS`), nicht fest 1 s.
- Eine Saite, die zweimal ihre Dämpferzeit zu ist, ruht und wird null; eine Saite, die nie offen war, solange der Körper Kraft
  trug, wird nicht gerechnet (sie bleibt genau null). So hängt das Ergebnis nur an den Strecken, nicht an der Lage der Blöcke.
- `reichweite(offen, kraftEnde)`: wie weit eine Rechnung reicht und welche Saiten mit Dämpfer sie überhaupt anregen kann, je
  Saite bis wann (−120 dB nach dem Ende der Anregung). Nur diese Strecken bestimmen das Ergebnis.
- Die Falle aus 31e-1 (ω² statt ω_k² am bewegten Ende, `statisch`) ist übernommen.

**App** (`loop/Mitschwingen.hpp`, `.cpp`):

- `mitschwingenImKanal`: je Kanal und Instrument mit Kern `hammerString` und Körper die Fenster zwischen zwei Mal Treten des
  Sustain-Pedals, Grenzen auf 20 ms (120 Takte bei 6 kHz — so fällt jeder Anfang bei 44,1 / 48 / 88,2 / 96 kHz auf einen ganzen
  Frame). Die Töne wie `plane` (`toeneImClip`, Stelle über `Loop::zeitachse()` mit Swing und Versatz), der Schnitt am nächsten
  Anschlag derselben Stimme, der Faktor = Rest der Anschlagstufe × Lautstärke des Musters. Offen: Sustain getreten, Taste
  gehalten (wie `gehaltenBis` ohne Sustain: Note und Sostenuto), ab `undampedFrom` immer; über die Naht des Durchlaufs periodisch.
- **Der Name** `mit:1|<instrument>|<ende>|T<ab>;<bis>;<faktor>;<ton>|…|O<taste>:<von>-<bis>,…` (Takte bei 6 kHz ab dem
  Anfang des Fensters): Instrument, je Ton Name, Anschlag, Ende der Kraft im Fenster und Faktor, je Saite mit Dämpfer, die das
  Fenster anregen kann, ihre Strecken bis sie still ist, dazu das Ende der Rechnung. Er hängt nicht an der Rate der Ausgabe und
  nicht an der Lage im Loop; der Tonspeicher merkt ihn unter Rate und Abdruck des Instruments (`tonSchluessel`). Längster Name
  der Nocturne: 35 416 Zeichen.
- **Die Kräfte:** `rendereTon` legt die Kraft jedes Tons der Schicht bei 6 kHz in den Tonspeicher (`legeKraftAb`, Schlüssel
  `kraft|…`); ein Fenster holt sie (`kraftFuer`) oder rechnet den Ton. `rechneEinmal` (Tonspeicher) lässt ein Fenster auf einen
  Ton warten, den ein anderer Thread gerade rechnet, statt ihn zweimal zu rechnen; der Tonauftrag reiht ein Fenster um die Strecke
  seiner Kräfte später ein (`setzeFolge`).
- **Im Ablauf** (`plane`): je Fenster eine Stimme mit einem Schlag am Anfang, die sich nicht schneidet (wie Freeze, FV1 a), mit
  Fader, Lautstärke des Loops, Bus, Expression und Panorama des Clips seines ersten Tons; ihr Nachklang reicht über die Naht.
  `klangNamen` nennt dieselben Namen. Ein Instrument ohne Körper oder ohne Kern bekommt kein Fenster; seine Töne und Schläge
  bleiben, wie sie waren (Test).
- **Freeze, Sanduhr, Bounce (FZ8 a):** `LoopClip::mitschwingenImLoop` trägt in der Fassung eines Clips die Fenster, die im
  ganzen Loop mit einem seiner Töne beginnen; ein eingefrorener Clip regt im Loop weiter mit an, seine eigenen Fenster stecken in
  seiner Wellenform. Der Abdruck (`clipAbdruck`) nimmt die Fenster mit Inhalt der Instrumente auf.
- `kKlangfassung` 9.

## Messung am `nocturne_demo` (205 s, 633 Töne, 60 Fenster, 48 kHz)

Zwei Läufe (S302, abends; der Rechner warm, keine Taktprobe — die absoluten Zeiten schwanken, die Verhältnisse sind je Lauf am
selben Stand gemessen):

| | ohne Mitschwingen (wie 31e-1) | mit Fenstern (gebaut) | in einem Zug (zum Vergleich) |
|---|---|---|---|
| Auftrag, 4 Threads, leerer Tonspeicher | 25,3 / 26,8 s | 49,8 / 51,5 s (×1,92–1,97) | – |
| Mitschwingen allein, ein Thread, Kräfte im Speicher | – | 61 / 81 s = 0,30–0,40 s je s Klang | 41 s = 0,20 s je s Klang |
| Speicher des Mitschwingens (48 kHz Stereo) | – | 320 MB (36 % der Töne) | 75 MB |
| Kräfte bei 6 kHz | – | rund 70 MB | rund 70 MB |
| Tonspeicher zusammen | 889 MB Töne | 1279 MB | – |
| erster Klang / erstes Fenster | 0,25–0,27 s / – | 0,27–0,33 s / 1,30–1,36 s | erst nach allen Tönen |
| eine Note lauter: neu zu rechnen | – | Median 1, höchstens 3 Fenster | alles |
| eine Note einen Schritt länger | – | Median 1, höchstens 6 | alles |
| ein Pedalpunkt einen Schritt später | – | Median 8, höchstens 10 | alles |

Die Fenster zusammen rechnen 1,5- bis 2-mal so lang wie ein Zug: jedes rechnet seinen Nachklang über die folgenden Fenster für
sich (im Mittel klingt ein Fenster 14 s gegen 3,4 s Kraft — die Saiten ohne Dämpfer und die Bass-Saiten unter dem nächsten Pedal;
die Reichweite für die Namen beträgt zusammen das 9,6-Fache des Stücks). Vor dem Überspringen nie angeregter Saiten waren es 91 s.

Varianten am selben Lauf (nur gemessen, nicht eingestellt):

- Strecken im Namen bis −60 statt −120 dB: Klang gleich auf −124 dB, Bearbeitungen fast gleich (Pedalpunkt Median 7 statt 8) —
  die Einteilung hängt nicht an dieser Schwelle, sondern am Nachklang.
- Ein Fenster endet, wenn es 80 dB unter seiner Spitze bleibt (statt 120): 198 MB statt 320 MB, Unterschied −84 dB gegen das
  Mitschwingen; bei 60 dB 166 MB, −65 dB.
- In einem Zug gegen die Summe der Fenster: −98 dB.

## Prüfungen (Tests)

- `test_InstrumentModelsMitschwingen.cpp` (3 Fälle): Pegel gegen den Prototyp −8,12 dB (Prototyp −8,1), 210 Körpermoden, 2023
  Saitenmoden, 1143 Teiltöne, 20 % über dem Verlust der Kurven, Taste 57 Teilton 1 1,824 gegen 1,726 1/s (wie 31e-1); Fenster
  summieren sich zum Ganzen auf −110 dB, jedes nur mit den Strecken seiner Reichweite; doppelte Kraft gibt Bit für Bit den
  doppelten Druck; ohne Kraft still; eine Taste ohne Stegpunkt regt nichts an.
- `test_LoopMitschwingen.cpp` (6 Fälle): Name hin und zurück; je Treten ein Fenster, dieselben Namen in `klangNamen` und
  `plane`, die Töne unverändert; Upright, Honky-tonk, Electric Grand und ein Instrument ohne Kern ohne Fenster; die Fensterklänge
  gegen ein Fenster über alles −111 dB, Mitschwingen −9,2 dB gegen die Töne; die Fenster folgen der Tempo-Spur; der Messfall.

## Werte der Loops

`kKlangfassung` 8 → 9. Neu geschrieben (Release-clang, `LUMIVIZ_GANZE_STUECKE=1`, nur die zwölf Loops mit `grand_piano`,
`grand_piano_glass` oder `grand_piano_glass_thin`; die Instrumente selbst rechnen einzelne Töne und bleiben): `werte/loop_werte.txt`
und `werte/klangfassung.txt` (dazu nur die Zeile `klangfassung 9`). Größte Spitze / Summe der Beträge vorher → nachher:

| Loop | Spitze | Summe der Beträge |
|---|---|---|
| full/arban | 0,8709 → 0,8828 | −0,6 % |
| full/ballade_op23 | 0,8858 → 0,8351 | −2,9 % |
| full/etude_op10_4 | 0,8857 → 0,8797 | −0,0 % |
| full/guilmant | 0,8710 → 0,9737 | +1,7 % |
| full/kuehreihen | 0,8709 → 0,8696 | −0,1 % |
| full/nocturne_cis_moll | 0,8861 → 0,8868 | −0,2 % |
| full/nocturne | 1,4040 → 1,3507 | −0,4 % |
| full/prelude_op28_15 | 0,8860 → 0,9522 | +0,8 % |
| full/prelude_op28_4 | 0,8861 → 0,7770 | −1,7 % |
| grand_piano | 0,6327 → 0,6308 | −1,0 % |
| grand_piano_demo | 0,6525 → 0,6509 | −0,7 % |
| modelled_ensemble | 0,8861 → 0,8833 | +1,5 % |

Die Summe der Beträge sinkt in neun von zwölf Loops: das Mitschwingen ist teils gegenphasig zum Ton (die Saite nimmt am Steg
Energie auf; ohne Rückwirkung nach UF8 a bremst sie den Ton nicht, ihr Druck steht dem Druck des Tons aber zum Teil entgegen).

**Spitze LV1 a** (zwei Durchläufe): zwei Loops über −1 dBFS — `full/guilmant_morceau_op88_demo` −0,23 dBFS (Lautstärke 0,1959),
`full/prelude_op28_15_demo` −0,43 dBFS (0,6588); `nocturne_demo` +2,61 dBFS bleibt Ausnahme NP2 a. Die übrigen zehn halten
(−1,04 … −4,00 dBFS). **Nicht geändert:** die Lautstärke der zwei ganzen Stücke steht in `asset/loop/make_ganze_stuecke.py`;
ihr Neuschreiben ist vorgelegt, nicht getan.

## Nicht geprüft

- Nicht gehört; keine Aufnahme mit und ohne Pedal (wie 31e-1).
- Der Abspieler im Programm (Spieler, Audio-Callback, Vorab-Spielen) nur über Tonauftrag und Rechenkern im Test, nicht im Programm.
- Halbes Pedal (HP7 a) nicht: das Pedal wirkt als Schalter wie in der Planung (`kPedalSchwelle`).
- Una corda am mitschwingenden Chor nicht: die Saite schwingt mit allen Saiten des Chors.
- Mehrere Hammer-Schichten mit Körper an einem Instrument: nur die erste schwingt mit (`mitschwingSchicht`).
- Die Instrument-Pegelprobe (`Pegel.cpp`, Standardprobe) rechnet ohne Mitschwingen: sie nimmt nur Namen `inst:`, ein Fenster bleibt dort still.
- Der Klang beim Pan einer Schicht neben der Mitte und bei mehreren Mustern verschiedenen Panoramas im Kanal: das Fenster nimmt das Panorama des Clips seines ersten Tons (von Claude gesetzt).
- Die Modul-Doku (`InstrumentModels.md`, Liste der Header) und die Fassung der Bibliothek in `Solution.json` sind nicht nachgezogen; ebenso Konzept §4.1 (Stand 31e) und `Offene_Punkte.md`.

## Fragen

### MS1-1: Wie lang klingt ein Fenster?

**Ort:** `docs/audio/Spielweisen_Konzept.md` MS1 a; gebaut in `loop/Mitschwingen.cpp` (`rendereMitschwingen`) und
`InstrumentModels/hammer/Mitschwingen.cpp` (`rechne`, Schwelle `kMitschwingSchwelleDb`).

**Heutiger Wortlaut (MS1 a):** „Das Mitschwingen wird vorab je Pedalfenster gerechnet und als eigener Klang im Tonspeicher
gemerkt (31e-2). Exakt, merkbar, eine Änderung rechnet nur ihr Fenster neu; geschätzt 13 s auf einem Thread und 10 MB für die
Nocturne Op. 9 Nr. 2.“

**Problem:** Gemessen sind 61–81 s auf einem Thread und 320 MB, nicht 13 s und 10 MB. Jedes Fenster rechnet seinen Nachklang bis
120 dB unter seiner Spitze für sich (im Mittel 14 s), bei 48 kHz Stereo im Tonspeicher. Zusammen mit den Tönen (889 MB) liegt die
Nocturne bei 1279 MB, über der Vorgabe des Tonspeichers (1 GB) und über der Rückfragegrenze von UF9 a. Die Einteilung selbst
hält: eine Note ändert ein Fenster (höchstens 6), ein Pedalpunkt acht (höchstens 10) von 60.

**Optionen:**

- **a (Empfehlung):** Ein Fenster endet, wenn es 0,5 s lang 80 dB unter seiner Spitze bleibt: 198 MB (−38 %), Unterschied
  −84 dB gegen das Mitschwingen (−91 dB gegen den Ton). Einteilung, Namen und Tests bleiben; die Schwelle wird eine Konstante
  der Klangfassung.
- **b:** Wie gebaut (−120 dB): 320 MB, Unterschied ≤ −110 dB.
- **c:** Abschnitte in Folge statt Fenster: an jeder Pedalgrenze den Zustand der Saiten und des Körpers merken, der nächste
  Abschnitt rechnet von ihm weiter — exakt wie ein Zug (75 MB, 41 s auf einem Thread); eine Bearbeitung rechnet ab dem ersten
  betroffenen Abschnitt in Folge, bis der Zustand wieder gleich ist. Nicht gebaut; braucht neben dem Tonspeicher einen Speicher
  für Zustände (der Name eines Abschnitts hinge an allen davor).

**Warum die Empfehlung:** Den Ausschlag gibt, dass a dieselbe Rechnung mit derselben Einteilung ist und nur den Nachklang dort
abschneidet, wo er 80 dB unter dem Fenster liegt — gemessen 91 dB unter dem Ton (Energie über das Stück; nicht gehört). Der Speicher sinkt um 122 MB, die Fenster bleiben parallel und örtlich (eine Note: ein Fenster). Für b
spricht der kleinere Fehler, er bringt aber nichts Hörbares und kostet 122 MB. c ist exakt und am sparsamsten im Speicher, rechnet
aber in Folge auf einem Thread (41 s, eine Bearbeitung ab ihrer Stelle bis zum Abklingen — bei Legato-Pedal über viele
Abschnitte) und verlässt die Regel „der Name bestimmt den Klang“ des Tonspeichers. Kippt auf c, wenn der Speicher auch mit a nicht
reicht (die ganzen Stücke zusammen); auf b, wenn ein Hörtest am Ende eines Fensters einen Unterschied zeigt.

### MS1-2: Darf das Abspielen vor dem ersten Fenster beginnen?

**Ort:** `loop/Spieler.cpp` (`sicherVoraus`, `spieleVorab`), UF9 a.

**Heutiger Wortlaut (UF9 a):** „über 1 GB oder 1 s bis zum ersten Ton: Rückfrage“.

**Problem:** Der erste Ton ist nach 0,27–0,33 s da (ohne Mitschwingen 0,25–0,27 s), das erste Fenster nach 1,30–1,36 s. Das
Fenster beginnt bei 0 und gehört zum ersten Klang; der Spieler wartet heute auf es (wie auf jeden Klang an der Startstelle).

**Optionen:**

- **a (Empfehlung):** Der Spieler wartet wie gebaut auf das erste Fenster: rund 1 s mehr beim ersten Abspielen eines Flügels mit
  Körper, danach aus dem Tonspeicher sofort.
- **b:** Der Spieler beginnt, wenn die Töne da sind, und nimmt ein Fenster dazu, sobald es fertig ist: der Anfang des ersten
  Abspielens klingt ohne Mitschwingen und setzt es nach rund 1 s hörbar ein.

**Warum die Empfehlung:** Den Ausschlag gibt, dass a von Anfang an richtig klingt; b spart rund 1 s, aber der Klang springt beim
ersten Abspielen hörbar (gerade bei getretenem Pedal). Für b spricht die kürzere Wartezeit, sie fällt aber nur einmal je
Bearbeitung an. Kippt auf b, wenn die Wartezeit beim ersten Abspielen stört (wie der Kipppunkt von MS1 a).

### MS1-3: Lautstärke zweier ganzer Stücke (LV1 a)

**Ort:** `asset/loop/make_ganze_stuecke.py`, Wächter `Loop Spitze LV1 a`.

**Heutiger Wortlaut:** `guilmant_morceau_op88_demo` Lautstärke 0,1959, `prelude_op28_15_demo` 0,6588.

**Problem:** Mit dem Mitschwingen liegen ihre Spitzen bei −0,23 und −0,43 dBFS, über der Grenze −1 dBFS.

**Optionen:**

- **a (Empfehlung):** Nach der Regel von `loop_lautstaerke.py` (Ziel −1,05 dBFS) neu: Guilmant 0,1782, Prélude Nr. 15 0,6131;
  die zwei Loops neu schreiben, danach Spitze, Loop-Werte und Klangfassung dieser zwei.
- **b:** Erst nach MS1-1 neu einstellen (mit a von MS1-1 ändern sich die Spitzen rechnerisch um weniger als 0,01 dB — der
  abgeschnittene Rest liegt 80 dB unter dem Fenster; nicht gemessen).

**Warum die Empfehlung:** Den Ausschlag gibt, dass der Wächter sonst rot bleibt; die Werte folgen der festen Regel ohne eigene
Wahl. Für b spricht nur, die zwei Loops nicht zweimal zu schreiben — MS1-1 a ändert die Spitzen rechnerisch nicht merklich. Kippt auf b,
wenn MS1-1 auf c fällt (dann ändert sich die Rechnung).
