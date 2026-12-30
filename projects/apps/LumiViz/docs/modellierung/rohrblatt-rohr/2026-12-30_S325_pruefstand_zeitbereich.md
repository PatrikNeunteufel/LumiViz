# Klasse 8, Rohrblatt: Prüfstand im Zeitbereich und Bauart des Rohrs (37-4)

> **Sitzung:** S325 (2026-12-30), Opus 5.6; Schritt 37-4 des Teilplans 37 (RO4 a).  
> **Stand:** erledigt; RO13 a (Patrik S325).  
> **Gebaut:** nichts in den Bibliotheken; alles steht in den Proben (§7).

## Ergebnis

- **Die Nachstellung trifft.** Drei veröffentlichte Amplituden einer Klarinette stimmen auf −1,9 / +1,9 / −3,2 %, dazu Form und Grenzen beider
  Spielbarkeitskarten. Dafür musste eine Angabe anders gelesen und eine berichtigt werden (§2).
- **Der Zeitschritt stimmt.** Ein unabhängiger Löser gibt denselben Ton auf 0,08 Cent und die ungeraden Teiltöne auf 0,25 dB, schon bei 48 kHz.
- **Bauart:** Die Reflexion der ganzen Bohrung als Filter von 2048 Takten trifft die Resonanzen an allen 65 Griffen auf 3,2 Cent und 0,44 dB und
  bleibt passiv. Am Tenor geht das nur, wenn die Masse des Kegels als eigener Zustand läuft (§4). Die Modensumme rechnet halb so lang, ist aber an 52
  von 65 Griffen nicht passiv.
- **Welche Mode sich hält:** Das erste Register der Klarinette hält sicher. Das zweite Register der Klarinette und die tiefen Töne des Tenors
  halten mit einem festen Blatt **nicht** von selbst (§5). Das ist die Aufgabe von 37-5.

## 1. Der Zeitschritt

Das Blatt je Fläche, y zur Bahn hin, h = H − y die Öffnung:

- Blatt: M·y″ + R·y′ + K·y + k_c·⟨y_c − h⟩²·(1 + r_c·y′) = Δp, mit Δp = Blasdruck − Druck im Mundstück; y_c ist die Öffnung, bei der die Bahn
  berührt wird. Die Zunge drückt als steife Feder.
- Fluss: u = w·h·√(2|Δp|/ρ) + S_r·y′, h nie unter 0.
- Am Eingang liegen das Volumen des Mundstücks und beim Kegel eine Masse parallel zum Rohr.

Das Blatt läuft mit zentralen Differenzen, seine Dämpfung und die der Bahn implizit. Volumen und Masse laufen nach der Trapezregel. Damit hängt in
einem Takt alles linear an Δp außer der Wurzel, und es bleibt **eine quadratische Gleichung** je Takt. Es gibt keine Verzögerung zwischen Blatt und
Rohr und keine Iteration.

**Gegenrechnung** (drei Moden, Klarinettenblatt, 4500 Pa; scipy LSODA gegen den Prüfstand):

| Rate | Tonhöhe | Teilton 1 / 3 / 5 |
|---|---|---|
| 48 kHz | −0,08 Cent | −0,08 / −0,17 / −0,23 dB |
| 192 kHz | −0,02 Cent | −0,02 / −0,04 / −0,06 dB |
| 768 kHz | −0,01 Cent | 0,00 / −0,01 / −0,02 dB |

An der ganzen Bohrung ändern 96 und 192 kHz gegen 48 kHz höchstens 0,2 Cent und 0,03 dB. **Mehr Teilschritte braucht es nicht**; die Vorlage aus IC
rechnete vier.

## 2. Nachstellung 1: Chatziioannou, Pàmies-Vilà und Hofmann 2024

Zylinder 0,4126 m ohne Löcher, Rampe 4 ms, JASA Express Letters 4, 033201. Wie gedruckt eingesetzt, traf die Rechnung nicht: 1777 / 4424 / 0 Pa.
Ein Raster über Beginn und Steife der Bahn und den Radius zeigt warum:

- **`y_lay` = 0,246 mm ist die Öffnung, die beim Kontakt noch bleibt**, nicht der Weg des Blatts bis dahin. Das Raster fand den Beginn bei 0,163 mm
  Weg, und 0,41 − 0,246 = 0,164 mm. Der Text nennt die Größe auch „mouthpiece height“.
- **Die Steife der Bahn liegt bei rund 6,0·10⁶**, nicht bei den gedruckten 1,97·10⁶. Das stützt die Quelle selbst: Die linke Hälfte ihrer Abb. 3
  (Steife) und die rechte (Exponent) passen nur mit diesem Wert zusammen. Es ist unser **Schluss**, keine Angabe der Autoren.
- Der Radius fehlt in der Quelle; angenommen sind 7,5 mm.

| Fall | veröffentlicht | Prüfstand |
|---|---|---|
| 1,79·10⁷ Pa/m, 3000 Pa, knapp über der Schwelle | 673 Pa | 661 Pa (−1,9 %) |
| 1,79·10⁷ Pa/m, 4500 Pa | 3820 Pa | 3892 Pa (+1,9 %) |
| 0,20·10⁷ Pa/m, 4500 Pa, an der oberen Grenze | 3770 Pa | 3649 Pa (−3,2 %) |

Mit 7,0 oder 8,0 mm bleiben die beiden lauten Fälle innerhalb von 13 %; der Fall an der Schwelle ändert sich um 21 bis 27 %, weil die Amplitude dort
steil wächst. **Nicht angepasst und trotzdem getroffen:**

- die obere Grenze des Keils (bei 0,2·10⁷ rund 4500 Pa, bei 1,0·10⁷ rund 7900 Pa, im Original rund 4600 und 8000 Pa),
- die unspielbare Lücke links oben in Abb. 2,
- die Schwelle, die mit der Steife der Bahn erst ab rund 1,0·10⁷ steigt, und bei 1,8·10⁷ endet (Abb. 3 links),
- das Ende bei einem Exponenten zwischen 1,90 und 1,85 (Abb. 3 rechts).

**Folge:** Wer die Werte aus der [Bestandsaufnahme](2026-12-14_S274_bestandsaufnahme.md) übernimmt, setzt die Bahn als Öffnung ein.

## 3. Nachstellung 2: Colinot u. a. 2020, tiefes B des Alts

Blatt ohne Einheit (4224 1/s, Güte 1, ζ 0,6, ohne Bahn und Blattfluss). Die Lagen der Moden stammen von unserem Alt, die Höhen der ersten vier aus der
Abbildung der Autoren (6,6 / 8,6 / 10,3 / 9,2), denn eine Tabelle geben sie nicht. Der Vergleich ist deshalb **qualitativ**.

| Regime | veröffentlicht, γ | Prüfstand, γ |
|---|---|---|
| Standard, eine Schließung | 0,32 bis 0,69 | 0,28 bis 0,93 |
| Doppel, zwei Schließungen | 0,45 bis 0,73 | 0,48 bis 0,97 |
| zweites Register | um 0,8 | 0,60 bis 1,46 |
| Doppel, invertiert | 0,8 bis 1,1 | 0,96 bis 1,43, mit Lücken |
| invertiert | 0,6 bis 1,48 | 0,89 bis 1,53 |

Alle fünf Regime kommen vor, in derselben Reihenfolge und mit demselben Ende; mehrere sind beim selben Druck stabil. **Mit den Höhen unseres Alts**
(erste Resonanz 4,0 statt 6,6) verschwindet die Standardform fast ganz, und das zweite Register übernimmt. Die Höhe der ersten Resonanz gegen die zweite
ist also ein starker Hebel.

## 4. Bauart: Reflexion oder Modensumme

### Die Masse des Kegels

Gegen den Zylinder am Eingang gerechnet, klingt die Reflexion des Tenors lange nach: Mit 2048 Takten fehlen bis 36 Cent, und |R| erreicht 1,05. Ein Kegel
wirkt wie ein Zylinder mit einer Masse parallel am Eingang. Nimmt man sie als Zustand heraus (Länge 0,30 m, Wellenwiderstand mal 1,4; beides aus einem
Raster auf den kürzesten Rest), schrumpft der Rest hinter 2048 Takten auf ein Zwölftel. Am Realteil ändert das nichts, die Reflexion bleibt also passiv.
Gegen die Rechnung ohne Masse mit 8192 Takten weicht der Ton um 0,5 bis 1,4 Cent und höchstens 0,08 dB ab.

### Messung

48 kHz, alle Griffe, die ersten sechs Resonanzen mit dem Blatt belastet; größter Fehler.

| | Klarinette, 33 Griffe | Tenor, 32 Griffe |
|---|---|---|
| Reflexion 1024 Takte | 1,9 Cent, 0,60 dB | 49 Cent, neun Resonanzen fehlen |
| **Reflexion 2048 Takte** | **0,07 Cent, 0,02 dB** | **3,2 Cent, 0,44 dB** |
| Reflexion 4096 Takte | 0,00 Cent, 0,00 dB | 1,0 Cent, 0,42 dB |
| größtes \|R\| bei 2048 | 0,995 | 0,973 |
| Moden bis 6 kHz | 18 bis 24 Moden: 6,6 Cent, 3,4 dB; 20 Griffe nicht passiv | 30 bis 53: 88 Cent, 17 dB; 32 nicht passiv |
| Moden bis 12 kHz | 38 bis 52 Moden: 2,8 Cent, 1,9 dB; 22 nicht passiv | 60 bis 120: 45 Cent, 7,1 dB; 30 nicht passiv |
| Ton der Moden bis 12 kHz gegen die Reflexion | an 4 Griffen anderes Register oder still | an 27 Griffen |

Bei 44,1 kHz reichen 2048 Takte ebenso (0,05 und 2,7 Cent), bei 96 kHz braucht es 4096.

Die Pole der Modensumme stammen aus einer Anpassung nach Gustavsen und Semlyen. Über der Grenzfrequenz des Tonlochgitters verschmelzen die Resonanzen;
dort findet sie keinen passiven Satz. Eine Anpassung, die Passivität **erzwingt**, ist nicht gerechnet.

**Abstrahlung:** ein minimalphasiges Filter hinter der vorlaufenden Welle, für beide Bauarten gleich. Mit 512 Takten weicht es bis 9,8 dB ab, mit
**1024 Takten bis 1,2 dB** (100 Hz bis 12 kHz, bis 40 dB unter dem größten Wert).

### Kosten je Griff

| | Reflexion 2048 + 1024 | Modensumme bis 12 kHz + 1024 |
|---|---|---|
| Rechenzeit, Anteil der Echtzeit | 1,4 bis 1,6 % | 0,65 bis 0,8 % |
| Speicher | 24 KiB | 9 bis 11 KiB |
| Laden, ein Thread | Klarinette 0,16 s, Tenor 0,8 bis 0,9 s | dazu die Suche der Pole, rund 1,3 s (Python) |

Die Grenze von 4,6 % halten beide. Die Ladezeit steckt fast ganz in der Impedanz auf 8192 Punkten und in der Abstrahlung; die Filter selbst brauchen 1 ms.
Alle 32 Griffe des Tenors sind rund 27 s auf einem Thread, geteilt auf zehn Threads rechnerisch rund 3 s. Ein Stück braucht nur seine eigenen Griffe.

**Griffwechsel:** Die Reflexionen zweier Griffe werden über 10 ms gemischt. Beide sind gegen denselben Wellenwiderstand höchstens 1, also auch jede
Mischung: Der Wechsel kann keine Energie zuführen. An sechs Wechseln blieb der Druck unter 5,4 kPa. Fünf landen auf dem Ton des zweiten Griffs allein, der
sechste (Tenor, A♯3 nach E4) in einem anderen Regime.

## 5. Welche Mode sich hält

Alle Griffe, vier Lippen (lose bis sehr fest; Richtung nach Muñoz Arancón, **Größen angenommen**), zehn Blasdrücke, vier Anfänge. „Geführt“ heißt: 0,2 s
lang wird die Schwingung im Zielregister vorgegeben, danach läuft sie allein.

- **Klarinette, erstes Register (19 Griffe):** Alle sprechen an, an jeder Lippe, ab 3 kPa (lose) bis 5 kPa (sehr fest). Das passt zu den gemessenen
  Blasdrücken von 2,3 bis 6,4 kPa.
- **Klarinette, zweites Register (14 Griffe):** Mit der Zunge und mittlerer Lippe sprechen nur **2** an, A4 und A♯4. Geführt halten sich 8, mit loser
  Lippe bei 3 kPa alle 14. Der Zustand ist also stabil, wird aber von selbst nicht erreicht; das Rohr bleibt im ersten Register.
- **Tenor, erstes Register (16 Griffe):** Ab F♯3 meist sicher. Von A♭2 bis F3 springt der Ton je nach Druck ins zweite oder dritte Register. Geführt halten
  sich alle 16.
- **Tenor, zweites Register (16 Griffe):** C4 bis A4 sprechen meist an, B4 und C5 selten, C♯5 fast nie, D5 und D♯5 nie, auch geführt nicht.
- **Tenor, obere Grenze:** Mit der mittleren Lippe verstummen fast alle Griffe über 4 kPa, das ist der Schließdruck dieses Satzes.

**An der Bohrung liegt es am Tenor nicht erkennbar:** Seine erste Resonanz liegt nach [37-3](2026-12-30_S325_loecher_saxophon_fagott.md) im Mittel 0,8 dB
neben der Messung. Die zweite ist auch am echten Instrument in der Tiefe rund doppelt so hoch.

**Hebel**, je eine Größe des Blatts geändert, mittlere Lippe; Griffe, die bei mindestens einem Druck richtig ansprechen (Zunge / geführt):

| Größe | Klarinette, Register 2 von 14 | Tenor, Register 1 von 16 | Tenor, Register 2 von 16 |
|---|---|---|---|
| wie gegeben | 2 / 8 | 14 / 16 | 11 / 13 |
| Breite mal 0,7 | 0 / 1 | 14 / 16 | 11 / 10 |
| Breite mal 1,4 | 3 / **14** | **16** / 16 | 11 / 13 |
| Dämpfung mal 0,4 | 2 / 8 | 15 / 16 | 12 / **16** |
| Dämpfung mal 2,5 | 2 / 8 | 15 / 16 | 9 / 9 |
| Masse mal 2,5 | 2 / 12 | **16** / 16 | **15** / 15 |
| Masse mal 6 | 3 / **14** | 8 / 13 | 11 / **16** |
| Bahn mal 0,3 | 3 / **14** | 15 / 16 | 11 / 12 |
| ohne Blattfluss | 3 / 11 | 15 / 16 | 13 / **16** |

Kein einzelner Hebel bringt das zweite Register der Klarinette von selbst zum Klingen; mehrere machen es stabil. Offen ist damit, wie der Ansatz dorthin
führt.

## 6. Entscheid

**RO13 a (Patrik S325): Das Rohr ist je Griff die Reflexion der ganzen Bohrung** als Filter von 2048 Takten (bei 96 kHz 4096). Beim Kegel läuft die Masse
am Eingang als eigener Zustand, die Abstrahlung ist ein Filter von 1024 Takten, beim Griffwechsel werden zwei Reflexionen gemischt. Verworfen: b (Summe
von 40 bis 120 Moden je Griff). Kippt zu b, wenn eine Anpassung, die Passivität erzwingt, alle 65 Griffe trifft und die Rechenzeit knapp wird, oder wenn
das Laden zu lange dauert.

### Was 37-5 übernimmt

- Der Einsatz ins zweite Register der Klarinette und die tiefen Töne des Tenors (§5), mit den Hebeln oben.
- Das Ersatzvolumen: Das Blatt trägt seine Nachgiebigkeit selbst. Am Tenor sind das 2,9 der 3,25 cm³; für das Mundstück bleibt der Rest. Wer das
  Volumen aus 37-3 zusätzlich einsetzt, zählt doppelt.
- Die Klarinette liegt mit diesem Blatt 21 bis 38 Cent zu tief, das Volumen des Blatts war dort nicht eingerechnet.

## 7. Proben

- [Zeitschritt](proben/2026-12-30_S325_zeitschritt.hpp), gemeinsamer Kopf; gebaut mit [diesem Skript](proben/2026-12-30_S325_zeitschritt_bau.bat).
- [Nachstellung 1](proben/2026-12-30_S325_zeitschritt.cpp): `chatz`, `lay`, `variants`, `grid`, `rate`; je wenige Sekunden.
- [Bauart](proben/2026-12-30_S325_bauart.cpp): `export`, `reference`, `loop` (gut 2 min), `modes`, `time`, `change`.
- [Pole der Modensumme](proben/2026-12-30_S325_modenfit.py): 22 s, braucht `export`.
- [Regime](proben/2026-12-30_S325_regime.cpp): `ode`, `mass`, `raster`, `levers`, `colinot`; je bis rund 10 s.
- [Gegenrechnung mit scipy](proben/2026-12-30_S325_gegenrechnung.py).
