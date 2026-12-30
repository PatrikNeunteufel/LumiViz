# Klasse 8, Rohrblatt: Löcher der Saxophone, Nebenlöcher und Dämpfung des Fagotts (37-3)

> **Sitzung:** S325 (2026-12-30), Opus 5.6; Schritt 37-3 des Teilplans 37 (RO4 a).  
> **Stand:** erledigt; RO10 a, RO11 a, RO11-1 a, RO12 a (Patrik S325).  
> **Gebaut:** die drei Saxophone, acht Löcher und die Lage bis F4 am Fagott in `InstrumentModels/woodwind/Bores`, der Verlust an den
> Polstern in `common/Tube` (`InstrumentModels` 0.83.0). Noch kein Kern, kein Instrument klingt dadurch anders.

## Ergebnis

- **Saxophone:** Ein Loch je Halbton, dessen Ort aus der Tonhöhe folgt, reicht aus. Damit liegen am Sopran, Alt und Tenor alle Griffe des
  ersten Registers auf 0 bis +4 Cent. Die zweite Resonanz trifft die Messungen am Tenor im Mittel auf 4 Cent (Streuung 17).
- **Die Anpassung an die Messung der UNSW bringt am Tenor fast nichts** (Streuung von f₂/f₁ 21 gegen 17 bis 23 Cent). Was dort abweicht, steckt in
  der Bohrung, nicht in den Löchern. Am Sopran bringt sie mehr.
- **Die wirksame Länge** trifft die tiefen Griffe ebenso gut, versagt aber oben und kennt kein Registerloch.
- **Den echten Saxophonen fehlt Güte:** 25 bis 51 statt 53 bis 61 in der Rechnung. Ein Verlust an den geschlossenen Polstern erklärt das meiste.
- **Fagott, Dämpfung:** geklärt. Das Verlustmodell ist richtig; Grothes tiefste Spitze ist gemessen und gerechnet zu niedrig (§5).
- **Fagott, fehlende Töne:** acht gerechnete Löcher schließen die Lücken zwischen B♭1 und F3. Die zweite Resonanz derselben Griffe trägt
  bis F4, die dritte bis B♭4.

## 1. Was die Quellen hergeben

| Instrument | Bohrung | Löcher | Vergleich |
|---|---|---|---|
| Tenor | Profil in Jensch & Grothe 2021 Abb. 3; Kegel 1,52° nach Chen u. a. 2009 | Orte in Abb. 3, Radien in Abb. 4 (18 Werte, Vektordaten) | UNSW, je Griff |
| Alt | 6,25 mm + 0,028 · x, Petersen u. a. 2020 | 17 Orte in Ukshini & Dirckx 2025 Abb. 2, **Größen nur als Symbole** | fünf Kurven, siehe §3 |
| Sopran | Kegel 1,74° ab 9,2 mm Durchmesser, Mundstück 2,25 cm³ (Chen u. a. 2009) | nicht gefunden | UNSW, je Griff |

Der Teilplan nannte vier Kurven des Alts, gefunden sind fünf: tiefes B (Colinot 2020), tiefes C und G (Doc & Vergez 2015), G♯ und C5 (Petersen
2020). Sie stammen von mindestens zwei Instrumenten. Alle Griffe hier sind **geschriebene** Noten.

Aus den Abbildungen gemessen ([Ablesung](proben/2026-12-30_S325_saxophon_abbildungen.py)): Ein Bildpunkt sind am Tenor 1,7 mm längs und
1 mm im Radius. Lochradius durch Bohrungsradius liegt am Tenor zwischen 0,30 und 0,66; die Autoren nennen 0,54 ± 0,08.

**Angenommen, nicht belegt:** Kaminhöhe 4 mm (mit 3 oder 6 mm ändert sich f₂/f₁ am Tenor im Mittel um 1 bis 2 Cent), Becher an Alt und Sopran
nach dem Tenor geformt, Teller über den Löchern ohne Wirkung.

## 2. Die drei Wege

1. **Ein Loch je Halbton.** Die Lochgröße folgt am Alt und Sopran dem Verhältnis des Tenors. Das tiefe B♭ stellt die Länge des Kegels, danach
   stellt von unten nach oben jede Note den Ort ihres Lochs. Mundstück und Blatt haben zusammen das Volumen der fehlenden Kegelspitze.
2. **Anpassung an die Messung** der UNSW: Orte, Radien und Volumen gemeinsam, Start bei Weg 1. Gerechnet nur, um den Gewinn zu kennen. **Die
   angepassten Werte sind nicht abgelegt**; übernehmen dürfte man sie nur mit Erlaubnis der UNSW.
3. **Wirksame Länge:** ein Kegel ohne Löcher, je Note so lang, dass der Grundton stimmt.

Abweichung von der Messung, Mittel ± Streuung über die Griffe B3 bis C♯5:

| Instrument, Weg | f₁, Cent | f₂/f₁, Cent | f₃/f₁, Cent | Höhe 1 / 2 / 3, dB |
|---|---|---|---|---|
| Tenor, nur die Zeichnung | +33 ± 19 | −14 ± 36 | −10 ± 25 | +2,2 / +3,0 / +4,7 |
| Tenor, **Weg 1** | −7 ± 8 | **+3 ± 23** | −11 ± 25 | +2,1 / +3,4 / +7,6 |
| Tenor, **gebaut** | −8 ± 7 | **+4 ± 17** | −10 ± 27 | +2,1 / +3,3 / +7,9 |
| Tenor, Weg 2 | +2 ± 6 | −3 ± 21 | −15 ± 23 | +2,3 / +3,6 / +7,9 |
| Tenor, Weg 3 | −8 ± 8 | −3 ± 28 | +13 ± 32 | +1,8 / +2,4 / +5,0 |
| Sopran, **Weg 1** | +34 ± 42 | +29 ± 15 | −31 ± 70 | +2,4 / +5,9 / +11,6 |
| Sopran, **gebaut** | +40 ± 35 | +31 ± 22 | −28 ± 81 | +2,3 / +5,9 / +11,9 |
| Sopran, Weg 2 | +1 ± 7 | −2 ± 13 | −44 ± 57 | +2,8 / +6,3 / +12,1 |
| Sopran, Weg 3 | +40 ± 36 | +44 ± 22 | +22 ± 68 | +2,5 / +5,5 / +13,6 |

**„Gebaut“ ist Weg 1 in einem zweiten Durchgang.** Der erste setzt die Löcher von unten nach oben; Palmklappen, Registerlöcher und die Löcher darüber
fehlen dabei noch. Geschlossen vergrößern sie das Volumen und zogen die tiefen Töne am Sopran bis 33 Cent herunter. Beim Einbau fiel das auf. Der
zweite Durchgang bestimmt alle Orte mit allen Löchern; sie rücken um höchstens 15 mm. Die Vergleiche der Wege bleiben gültig, weil alle drei ohne
diese Löcher gerechnet sind.

Lesehilfe: Am **Sopran** ist f₁ kein Fehler des Modells. Mit dem Ersatzvolumen des Blatts liegt das gemessene Instrument oben bis 122 Cent zu
tief, Weg 1 ist dagegen auf die Tonhöhe gestellt. Die Zeile „nur die Zeichnung“ und Weg 3 des Tenors rechnen mit der gezeichneten Bohrung,
Weg 1 und 2 mit dem geraden Kegel.

**Die Bohrung des Tenors** ist aus der Zeichnung nicht genau genug. Mit ihr fällt f₂/f₁ nach oben ab (1,91 an A4, gemessen rund 1,98), und keine
Verschiebung der Löcher behebt das. Der gerade Kegel von 1,52° mit dem Volumen der fehlenden Spitze (9,9 cm³) hält f₂/f₁ zwischen 1,98 und
2,04. Seine Länge folgt dabei zu 1508 mm, gebaut 1497 mm; die Bestandsaufnahme (S274) nennt 1490 mm, ohne zu sagen, ob mit Mundstück.

## 3. Alt gegen die veröffentlichten Kurven

Erste drei Resonanzen, fünf Griffe:

| Rechnung | Mittel, Cent | Streuung, Cent |
|---|---|---|
| Zeichnung (Orte aus Ukshini & Dirckx, Größen nach dem Tenor) | −13 | 78 |
| **Weg 1** | **+4** | **35** |
| **gebaut** | **+8** | **35** |
| Weg 3 | +51 | 141 |

- Mit den Orten der Zeichnung liegen die Griffe auf −126 bis +71 Cent. Die gerechneten Orte weichen von ihr um −46 bis +50 mm ab: unten liegen
  die Löcher tiefer, oben höher. Woran das liegt, ist **nicht geklärt**; die Größen fehlen, und die Autoren nennen die Lage im Bogen selbst ungenau.
- Weg 3 scheitert an C5: Die dritte Resonanz liegt dort 559 Cent zu hoch und ist 18 dB zu stark, weil das Gitter der offenen Löcher fehlt.

## 4. Lage, Höhe und Verhältnisse je Griff (gebaut)

Cent gegen gleichstufige Stimmung (440 Hz, 26,85 °C, mit Ersatzvolumen des Blatts 1,1 / 2,3 / 3,25 cm³), Höhen der ersten drei Resonanzen in
MPa·s/m³, ohne Verlust an den Polstern:

| Griff | Sopran: Cent | f₂/f₁ | f₃/f₁ | Höhen | Alt: Cent | f₂/f₁ | f₃/f₁ | Höhen | Tenor: Cent | f₂/f₁ | f₃/f₁ | Höhen |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| B♭3 | +4 | 2,021 | 3,025 | 64 / 114 / 134 | +3 | 2,016 | 3,021 | 38 / 67 / 78 | +2 | 1,992 | 2,984 | 27 / 48 / 59 |
| B3 | +3 | 2,020 | 3,015 | 72 / 134 / 153 | +2 | 2,015 | 3,016 | 43 / 78 / 89 | +1 | 1,993 | 2,983 | 30 / 55 / 69 |
| C4 | +3 | 2,019 | 3,013 | 80 / 147 / 162 | +2 | 2,015 | 3,016 | 47 / 85 / 94 | +2 | 1,994 | 2,982 | 32 / 61 / 75 |
| C♯4 | +3 | 2,016 | 3,006 | 87 / 159 / 166 | +2 | 2,013 | 3,014 | 52 / 92 / 96 | +2 | 1,995 | 2,981 | 35 / 66 / 78 |
| D4 | +2 | 2,008 | 2,977 | 94 / 165 / 148 | +2 | 2,007 | 2,995 | 56 / 95 / 87 | +1 | 1,993 | 2,966 | 39 / 69 / 73 |
| D♯4 | +2 | 2,008 | 2,998 | 103 / 179 / 153 | +1 | 2,008 | 3,017 | 61 / 103 / 92 | +2 | 1,996 | 2,986 | 42 / 76 / 80 |
| E4 | +2 | 2,003 | 2,985 | 111 / 184 / 128 | +1 | 2,005 | 3,014 | 66 / 106 / 81 | +1 | 1,996 | 2,985 | 46 / 79 / 73 |
| F4 | +1 | 2,000 | 3,001 | 122 / 199 / 124 | +1 | 2,003 | 3,033 | 72 / 114 / 85 | +1 | 1,997 | 3,002 | 50 / 87 / 80 |
| F♯4 | +1 | 1,990 | 2,919 | 132 / 200 / 65 | +1 | 1,997 | 2,992 | 78 / 116 / 58 | +1 | 1,992 | 2,973 | 55 / 89 / 63 |
| G4 | +1 | 1,997 | 3,078 | 145 / 217 / 134 | +1 | 2,004 | 3,077 | 85 / 125 / 57 | +1 | 1,998 | 3,035 | 60 / 98 / 79 |
| G♯4 | 0 | 1,995 | 3,078 | 158 / 223 / 147 | +1 | 2,005 | 3,100 | 93 / 129 / 91 | 0 | 1,999 | 3,050 | 66 / 103 / 89 |
| A4 | +1 | 1,995 | 3,073 | 171 / 220 / 122 | 0 | 2,008 | 3,104 | 100 / 127 / 78 | 0 | 2,000 | 3,052 | 71 / 104 / 82 |
| B♭4 | 0 | 2,002 | 3,100 | 187 / 227 / 113 | 0 | 2,018 | 3,135 | 109 / 132 / 77 | 0 | 2,004 | 3,074 | 77 / 111 / 85 |
| B4 | 0 | 2,011 | 3,117 | 203 / 230 / 80 | 0 | 2,029 | 3,162 | 118 / 135 / 70 | 0 | 2,011 | 3,091 | 84 / 115 / 84 |
| C5 | 0 | 2,004 | 2,831 | 217 / 205 / 31 | 0 | 2,030 | 2,952 | 126 / 123 / 23 | 0 | 2,009 | 2,963 | 90 / 110 / 36 |
| C♯5 | 0 | 2,041 | 3,133 | 235 / 223 / 37 | 0 | 2,061 | 3,215 | 136 / 134 / 49 | 0 | 2,028 | 3,122 | 98 / 121 / 74 |

**Zweites Register** (Registerloch 2 mm Durchmesser, 6 mm lang, zweites Loch bis G♯5, erstes ab A5; vier Löcher für D6 bis F6 auf die zweite
Resonanz gestellt): D5 bis C♯6 liegen am Tenor auf −5 bis +27 Cent, am Alt auf 0 bis +52, am Sopran auf −7 bis +37. C♯6 ist an allen dreien
der höchste oder fast der höchste Wert. Das stimmt in 37-5 der Ansatz. Das Loch für F♯6 ist nicht gerechnet.

### Güte und Polster

An den fünf Kurven des Alts ist die Güte der Resonanzen gemessen kleiner als gerechnet. Lässt man jedes **geschlossene** Loch einen kleinen Teil
des Schalls schlucken, den es trifft (1,8 % einer freien Welle, unter 250 Hz linear weniger), trifft sie besser. Der Wert ist an diesen Kurven
abgelesen:

| Güte der ersten Resonanz | B3 | C4 | G4 | G♯4 | C5 |
|---|---|---|---|---|---|
| gemessen | 25 | 32 | 36 | 41 | 51 |
| ohne Polster | 61 | 61 | 53 | 59 | 57 |
| mit 1,8 % | 26 | 26 | 37 | 41 | 55 |

**Gegenprobe am Tenor**, der dabei nicht benutzt wurde: Die Höhen liegen statt +2,1 / +3,4 / +7,6 dB im Mittel nur noch −0,8 / +0,2 / +5,1 dB
neben der Messung. Am Sopran sind es −1,9 / +3,0 / +9,3 statt +2,4 / +5,9 / +11,6; seine tiefsten Griffe werden dabei bis 6,6 dB zu schwach.
Dass es die Polster sind, ist ein **Schluss** aus dem Muster (viele geschlossene Löcher, viel Verlust), keine Quelle belegt den Wert. Undichte
Klappen sähen ähnlich aus.

**Nachtrag, mit allen Löchern:** Die Zahlen oben sind ohne Palmklappen, Registerlöcher und die Löcher darüber bestimmt. Auch deren Polster schlucken,
1,8 % sind damit zu viel ([Probe](proben/2026-12-30_S325_saxophon_polster.py)):

| Verlust je Polster | Alt, Güte der ersten Resonanz B3 / C4 / G4 / G♯4 / C5 | Tenor, Höhen 1 / 2 / 3, dB | Sopran, Höhen 1 / 2 / 3, dB |
|---|---|---|---|
| gemessen | 25 / 32 / 36 / 41 / 51 | – | – |
| 0 | 61 / 60 / 53 / 58 / 56 | +2,1 / +3,3 / +7,9 | +2,3 / +5,9 / +11,9 |
| 0,8 % | 34 / 34 / 36 / 39 / 49 | −0,5 / +1,1 / +6,1 | −1,2 / +3,9 / +10,4 |
| **1,0 % (RO11-1 a, gebaut)** | 31 / 30 / 34 / 36 / 47 | −1,0 / +0,7 / +5,7 | −1,9 / +3,5 / +10,1 |
| 1,4 % | 25 / 25 / 29 / 31 / 45 | −2,0 / −0,2 / +5,0 | −3,0 / +2,7 / +9,5 |
| 1,8 % (RO11 a) | 22 / 22 / 26 / 27 / 42 | −2,8 / −1,0 / +4,4 | −4,0 / +1,9 / +8,9 |

An der ersten Resonanz des Alts allein passt 1,0 % am besten. Tenor und Sopran gehen in diese Wahl nicht ein. Gebaut sind deshalb 1,0 % (RO11-1 a).

**Offen:** Die dritte Resonanz bleibt in der oberen Lage zu stark, am Sopran bis 17 dB. Einen Teil davon, im Mittel rund 2 dB, erklärt die gegenseitige Last der offenen Löcher
([37-7c §2](2026-12-30_S326_klangfarbe_ansatz.md)).

## 5. Fagott

### Dämpfung: das Verlustmodell ist richtig

37-2 ließ offen, warum die tiefste Spitze an B♭1 gemessen die Güte 8,7 hat und im Modell 22, während Grothes eigene Rechnung nahe an der Messung
liegt. Nachgerechnet an seiner Abb. 2.14 ([Kurven](proben/2026-12-30_S325_grothe_abb2_14.py), [Rechnung](proben/2026-12-30_S325_grothe_verluste.py)):

- **Am glatten Eichrohr** rechnen Grothe und wir dasselbe (238 gegen 239 MPa·s/m³ bei 78 Hz). Seine **Messung** liegt dort bei 161, also 3,4 dB
  zu niedrig, bei 744 Hz noch 1,1 dB. Die Messkette verliert unten selbst Höhe.
- **Seine gerechnete Fagottkurve** hat nur alle 2,3 Hz einen Punkt. Eine Spitze von 2,6 Hz Breite trifft sie nicht; daher 32 statt 51 bis 53.
- **Ab 300 Hz** liegt das echte Fagott 1 bis 1,7 dB unter Grothes Rechnung. Eine Verdopplung der Verluste ist damit widerlegt.
- Die genaue Formel statt der ersten Ordnung ändert an der tiefsten Spitze höchstens 10 %.

Unter 300 Hz bleibt ein Rest, den diese Messung nicht entscheidet, weil sie dort selbst zu niedrig liegt.

### Nebenlöcher

**Fund:** Petersen u. a. 2021 zeichnen neben Abb. 7 alle 32 Löcher eines heutigen Heckel, mit offen oder geschlossen für B♭1, B♭2 und F3. Aus den
Vektordaten sind die Orte auf 1 bis 2 mm lesbar ([Probe](proben/2026-12-30_S325_fagott_nebenloecher.py)). Ihre Tab. II gibt Radius und Kamin für zehn
davon; die Größen der übrigen 22 fehlen. Tabelle und Abbildung sind bei neun der zehn Löcher um eine Zeile gegeneinander verschoben. Die Abbildung passt zu
Rachors Hauptlöchern (Löcher 8 und 9 bei 634 und 669 mm, e und d bei 636 und 681), hier gilt deshalb sie.

**Ein Loch je fehlendem Halbton**, Ort aus der Tonhöhe, Größe aus den Nachbarn (Radius mal 0,8, angenommen):

| Ton | B1 | C♯2 | D♯2 | F♯2 | G♯2 | A♯2 | C♯3 | D♯3 |
|---|---|---|---|---|---|---|---|---|
| Ort ab S-Bogen, mm | 2219 | 1917 | 1674 | 1332 | 1166 | 1004 | 758 | 663 |
| nächstes Loch des heutigen Heckel | 2287 | 1853 | 1634 | 1324 | 1124 | 974 | 734 | 669 |

Die acht Löcher senken geschlossen die übrigen Griffe um höchstens 13 Cent. Alle 20 Töne liegen danach auf −12 bis +71 Cent, D3 und die Nachbarn
sind wie bisher die höchsten. Setzt man dieselben Löcher an die Orte des heutigen Heckel, liegen ihre acht Töne auf −26 bis +91 Cent: Die Bohrung
ist die eines frühen Heckel.

**Weitere geschlossene Löcher** (21 statt elf) senken alles um 3 bis 35 Cent, je nach ihren unbekannten Größen. Ein Teil des Versatzes von
+56 Cent gegen Grothes Fagotte an B♭1 ist damit belegt, nicht der ganze.

### Hohe Lage

| Töne | Resonanz | Cent |
|---|---|---|
| F♯3 bis F4 | zweite, Griffe F2 bis F3 | −34 bis +46 |
| F♯3 bis F4 | dritte, Griffe B♭1 bis B♭2 | −40 bis +32 |
| F♯4 bis B♭4 | dritte, Griffe B2 bis F3 | −46 bis +49, ohne G♯4 und A4 |

Bis F4 trägt also die zweite Resonanz ohne weitere Griffe. Darüber braucht es Gabelgriffe, zu denen hier keine Quelle liegt. Die zweite Resonanz
ist bis D♯3 stärker als die erste; welches Register spielt, entscheidet erst der Kern (37-6).

## 6. Entscheide (Patrik S325)

- **RO10 a: Alle drei Saxophone bekommen ein Loch je Halbton**, die Größe nach dem Tenor, der Ort aus der Tonhöhe, die Bohrung als gerader Kegel mit
  Mundstück und Blatt im Volumen der fehlenden Spitze. Verworfen: b (Tenor und Sopran an die UNSW anpassen, sobald sie es erlaubt), c (wirksame
  Länge). Kippt zu b, wenn der Sopran in 37-5 wegen seiner zweiten Resonanz nicht im Register bleibt.
- **RO11 a: Geschlossene Polster der Saxophone nehmen 1,8 % des Schalls auf**, unter 250 Hz linear weniger; der Wert ist angepasst. Die übrigen
  Instrumente bleiben unverändert. Verworfen: b (verlustfrei). Kippt zu b, wenn die tiefen Töne des Soprans in 37-5 deshalb nicht ansprechen.
- **RO12 a: Das Fagott bekommt acht gerechnete Löcher**, F♯3 bis F4 spielen auf der zweiten Resonanz der Griffe eine Oktave tiefer. Töne darüber
  bleiben weg, bis es eine Grifftabelle gibt. Verworfen: b (Orte des heutigen Heckel), c (dazu F♯4 bis B♭4 auf der dritten Resonanz). Kippt zu b
  mit der Bohrung eines heutigen Fagotts, zu c mit einer Grifftabelle für die hohe Lage.

- **RO11-1 a: Der Verlust je Polster ist 1,0 %** statt 1,8 %, angepasst an die erste Resonanz der fünf Alt-Kurven, mit allen Löchern (§4); ändert
  RO11 a. Verworfen: b (1,8 % behalten), c (1,4 %, angepasst an alle ausgewerteten Resonanzen). Kippt zu c, wenn die tiefen Töne in 37-5 zu leicht
  ansprechen, zu einem kleineren Wert, wenn die des Soprans nicht ansprechen.

### Was in der Bibliothek steht

- `sopranoSaxophone()`, `altoSaxophone()`, `tenorSaxophone()`: je 22 Löcher und 32 Griffe, geschrieben B♭3 bis F6. F♯6 fehlt.
- `bassoon()`: 19 Löcher und 32 Griffe, B♭1 bis F4.
- `ToneHole::padAbsorption`: Vorgabe 0, dann rechnet das Loch wie vorher.
- **Vereinfachung:** Für den Schall nach außen sind die Saxophone nicht gefaltet; der Ort des Bogens ist nicht belegt.

## 7. Proben

- [Rechnung des Rohrs in Python](proben/2026-12-30_S325_rohr.py), dieselben Formeln wie `Tube`.
- [Drei Wege](proben/2026-12-30_S325_saxophon_wege.py): rund 10 s, die Anpassung mit `fit` rund 40 s. Braucht die Dateien der UNSW, sie liegen nur
  lokal. Die Ausgabe enthält Vergleichszahlen je Griff und gehört nicht ins Repo.
- [Nebenlöcher und hohe Lage des Fagotts](proben/2026-12-30_S325_fagott_nebenloecher.py): 3 s.

- Die Tabellen in `Bores.cpp` schreibt `2026-12-30_S325_saxophon_wege.py dump`; dafür braucht es keine Messdatei.

Test: `test_InstrumentModelsWoodwind` (`*37-2*`, `*37-3*`).
