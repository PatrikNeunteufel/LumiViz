# Klasse 9, Luftstrahl: der Kern `jetPipe` (38-7c bis 38-7f)

> **Sitzung:** S331 (2027-01-01), Opus 5.6; Schritte 38-7c bis 38-7f des [Teilplans](2027-01-01_S331_teilplan_kern.md).  
> **Stand:** erledigt. Davor: [Rohr und Strahl](2027-01-01_S331_rohr_und_strahl.md) (38-7a, 38-7b).  
> **Code:** `InstrumentModels/woodwind/JetPipe`, `JetPipeCore`, `JetPipeGoals`; `InstrumentMeasure/JetPipeTuning`, `PipeTone`.  
> **Tests:** `test_InstrumentModelsJetPipe.cpp` (`*38-7c*`, `*38-7d*`), `test_InstrumentMeasureJetPipe.cpp` (`*38-7e*`, `*38-7f*`).

## 1. Ergebnis

- **Jede Taste spielt ihr Register,** an allen vier Vorlagen, bei neun Stärken und mit Geräusch und Schwankung (§3).
- **Lautheit, Dynamik und Tonhöhe** halten die Schwellen aus 38-1. Die **Klangfarbe** hält an der Altflöte; an der Querflöte bleiben H3 und H4 zu stark (§4).
- **Rechenzeit** höchstens 3,5 % der Echtzeit (die lokale Blockflöte 4,0 %), erlaubt sind 4,6 %. Die Kipppunkte von FL33 a greifen nicht.
- Der Kern ist noch in keinem Instrument: `.lvinst` folgen in 38-9, die [Spielweisen](2027-01-01_S331_spielweisen_probe.md) kamen mit 38-8 dazu.

## 2. Was der Kern rechnet

- **Vorlagen:** `flute` (Tasten 60–96), `alto_flute` (55–91), `shakuhachi` (62–86), `pipe_organ` (bis 38-9 `organ_pipe`; 36–96). Jeder Wert der Tafel hat eine Quelle oder ist als Annahme
  gekennzeichnet.
- **Stärke:** Blasdruck, Öffnung der Lippen und Zielen laufen vom pp zum ff (FL23 a). Die Pfeife hat festen Wind, dort ändert sich nur der Pegel.
- **Laufend:** *expression* und *breath* wirken auf die Stufe in dB, *pitch* und *vibrato* auf den Takt der Rechnung, *lip* auf Zielen und Öffnung.
- **Linie *lip*:** Öffnung mal oder durch 1,2, Zielen um 0,25 halbe Strahlbreiten. Gewählt unter mehreren Paaren: 591 von 594 Tönen blieben im Register; an den Enden der Linie
  ändert sich der Pegel um +2,5 und −3,2 LU.
- **Geräusch und Schwankung** nur mit Saat, nach FL27 a und FL28 a; ohne Saat ist jeder Ton Bit für Bit gleich.

## 3. Register und Tonhöhe

Gemessen nach 2 s Ton. „Mit Saat“: vier Saaten, die der Stimmer nicht kennt, bei pp, mf und ff.

| | ohne Saat | mit Saat | größte Abweichung ohne Saat | *lip* an den Enden |
|---|---|---|---|---|
| Querflöte | 333 / 333 | 444 / 444 | 1,2 Cent | 222 / 222 |
| Altflöte | 333 / 333 | 444 / 444 | 0,4 Cent | 222 / 222 |
| Shakuhachi | 225 / 225 | 300 / 300 | 0,3 Cent | 150 / 150 |
| Labialpfeife | 549 / 549 | 732 / 732 | 0,0 Cent | 366 / 366 |

**Blockflöte** (FL32 a, nur lokal, auf a′ = 440 Hz verkürzt): 24 / 24 ohne, 96 / 96 mit Saat, alle Töne innerhalb von 150 ms.

Zwei Befunde haben den Stimmer geändert:

- **Leise hohe Töne wachsen länger als 0,6 s.** Nach 0,6 s gemessen lagen die Stufen dort bis 6,5 LU falsch. Nachgestellt und geprüft wird darum nach 2 s.
- **Taste 85 der Shakuhachi hat zwei stabile Zustände,** 95 Cent auseinander. Das Geräusch beim Ansatz entscheidet, welcher gewinnt, in rund einem von zehn Tönen der falsche. Sechs
  Saaten der Suche übersahen das. Mit 24 Saaten findet sie eine Einstellung, bei der an 48 fremden Saaten je Stärke kein Ton kippt.

## 4. Schwellen aus 38-1

| | Neigung mf, LU je Oktave | Streuung um die Gerade, größte | größter Schritt | Dynamik | Einsatz in 150 ms: pp / mf / ff |
|---|---|---|---|---|---|
| Querflöte | 7,3 | 6,4 LU | 5,6 LU | 11,5 LU | 65 / 100 / 100 % |
| Altflöte | 7,2 | 6,9 LU | 4,5 LU | 10,9 LU | 43 / 100 / 100 % |
| Shakuhachi | 5,6 | 10,3 LU | 7,9 LU | 10,3 LU | 84 / 100 / 100 % |
| Labialpfeife | 0,3 | 2,6 LU | 1,8 LU | – | 79 / 79 / 79 % |

Die Shakuhachi spricht damit auch im mf an; im Prüfstand waren es 65 %.

**Bekannte Abweichungen** (mit Wert in `werte/jet_pipe_known.txt`, der Test wird rot, wenn eine wächst oder verschwindet):

- **Querflöte, Klangfarbe:** 19 von 72 Teiltönen liegen neben der Toleranz. Im zweiten Register ist H3 um 5,0 bis 8,3 dB zu stark, H4 im ff um 5,7 dB; im ersten Register liegen H3 und H4 nur im pp 5 bis 6 dB zu hoch, im dritten sind die
  hohen Teiltöne im mf und pp bis 8,5 dB zu schwach. Die Altflöte hält mit ihrer weiteren Toleranz (FL12 a) alle acht Gruppen.
- **Querflöte gegen die TU Berlin beim gleichen Pegel** (FL24 a, lokal gemessen vor dem letzten Nachstellen): H3 noch +5 bis +6 dB, H4 0 bis +3 dB. Im Prüfstand waren H3 bis H5 7 bis 15 dB zu stark.
- **Labialpfeife, Einsatz:** 79 statt 85 % in 150 ms; die Pfeifen der tiefen Oktave sind langsam (FL25 a).

## 5. Geräusch und Schwankung am Kern

Abstand des Geräuschs je Oktave zur Mitte der Sammlungen, 250 Hz bis 8 kHz, drei Saaten; Schranke 8 dB, für die Schwankung Faktor 2:

| | Geräusch pp / mf / ff, dB | Schwankung der Tonhöhe, Faktor | Schwankung des Pegels, Faktor |
|---|---|---|---|
| Querflöte | −4 bis +4 / −5 bis +1 / −3 bis +2 | 0,62 bis 1,29 | 0,70 bis 1,71 |
| Altflöte | −5 bis +6 / −5 bis +4 / −6 bis +2 | 0,62 bis 0,80 | 0,39 bis 0,86 |
| Labialpfeife, ein Zustand | −10 bis +6, bei 8 kHz +23 | 0,48 bis 1,22 | 0,22 bis 0,33 |

- **Altflöte:** Die Aufnahmen tragen Vibrato. Verglichen ist darum nur die Schwankung unter 2 Hz; die des Pegels liegt im ff mit 0,39 unter der Schranke.
- **Labialpfeife:** außerhalb der Schranke bei 250 und 500 Hz (je −10 dB), bei 8 kHz und im Pegel. Der Überschuss bei 8 kHz und die ruhigere Pfeife standen schon in 38-6.
- **Shakuhachi:** Am Kern nicht gegen ihre eigenen, lokalen Aufnahmen gemessen. Er rechnet mit demselben κ wie die Probe aus 38-6, die dort auf 3 dB traf.

## 6. Raten und Rechenzeit

- **Raten:** Bei 44,1, 48 und 96 kHz unterscheiden sich die Teiltöne bis 16 kHz um höchstens 0,002 dB.
- **Rechenzeit** eines Tons von 2 s auf einem Kern, mit Geräusch und Schwankung, im Leerlauf, größter Wert aus zwei Läufen: Querflöte 3,4 %, Altflöte 3,3 %, Shakuhachi 3,2 %, Labialpfeife
  3,5 %, Blockflöte 3,4 bis 4,0 %.
- **Geräusch:** Es wird in jedem Takt gezogen. Mit halber Rate fehlten der Altflöte im ff bei 8 kHz 9 dB, mit voller sind es 6 dB.
- **Stimmen:** je Flöte rund 3 bis 6 Minuten, die Pfeife wenige Sekunden.

## 7. Geprüft

- **Release-clang:** alle 1200 Unit-Fälle; Referenz `*38-*` (11) und `*37-*` mit den Fällen zur Fabrik (20); Integration `*Language German*` (3). Alles grün.
- **Testing-MSVC:** alle 1200 Unit-Fälle; Referenz `*38-*`, `*37-7f*`, `*37-7g*` und die Fälle zur Fabrik (21). Alles grün, die Abdrücke sind unter beiden Compilern gleich.
- `reedPipe` hat seine gemeinsamen Teile abgegeben (`PlayerValues`, `PipeTone`, Hilfen der Tafel) und rechnet unverändert: gleiche Abdrücke.
- **Nicht gefahren:** die übrige Integration und Referenz. Kein Instrument und kein Loop benutzt den Kern bisher.
