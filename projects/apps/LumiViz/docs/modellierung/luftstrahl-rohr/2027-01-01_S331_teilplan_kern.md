# Klasse 9, Luftstrahl: Teilplan des Kerns (38-7)

> **Sitzung:** S331 (2027-01-01), Opus 5.6; Vorlage zu Schritt 38-7 des Teilplans 38.  
> **Stand:** entschieden (Patrik S331: FL30 a bis FL33 a); erledigt (S331) — Berichte [38-7a, 38-7b](2027-01-01_S331_rohr_und_strahl.md) und [38-7c bis 38-7f](2027-01-01_S331_kern_jetpipe.md).  
> **Vorbild:** [Teilplan des Rohrblattkerns](../rohrblatt-rohr/2026-12-30_S326_teilplan_kern.md) (37-7).

## 1. Entscheide

- **FL30 a, Name:** Der Kern heißt `jetPipe`, angezeigt als „Jet pipe“, deutsch „Luftstrahl und Rohr“. Verworfen: `airJet`, `flute`. Kippt auf `airJet`, wenn ein
  Instrument mit Luftstrahl ohne Rohr dazukommt.
- **FL31 a, Schnittfolge:** §2, alle Instrumente gemeinsam. Verworfen: die Querflöte allein bis zum Stimmer. Kippt dorthin, wenn in 38-7b ein einzelnes
  Instrument die Rechenzeit sprengt.
- **FL32 a, Blockflöte CL 417** (führt FL4-1 a fort): Ohne Antwort des Museums bleiben die Maße lokal. Der Kern geht mit vier Vorlagen ins Repo; die Blockflöte
  läuft in jedem Schritt als lokaler Prüffall mit und kommt dazu, sobald das Museum zustimmt. Ist bis 38-9 keine Antwort da, wird neu vorgelegt. Verworfen:
  b (Maße mit Quelle jetzt ins Repo), c (die Blockflöte ruht).
- **FL33 a, Rate:** Der Kern rechnet immer mit 96 kHz wie `reedPipe` (RO20 a) und gibt in der Rate der Ausgabe aus; Zahlen in
  [§4 des Berichts](2027-01-01_S331_rohr_und_strahl.md). Verworfen: b (48 kHz). Kippt auf b, wenn der fertige Kern an einem Instrument über 4,6 % der
  Echtzeit kommt oder der Stimmer das pp der Querflöte bei 96 kHz nicht hält, bei 48 kHz aber schon.

## 2. Schnittfolge

| Schritt | Umfang | fertig, wenn |
|---|---|---|
| 38-7a | **Mund und Rohr:** Filter je Griff aus `woodwind/Flutes`, geteiltes Rohr, Abstrahlung der Öffnungen; gerechnet werden nur die gespielten Griffe | Impedanz wie die ganze Bohrung, passiv. **Haltepunkt**, wenn ein Loop länger als 3 s auf den ersten Ton wartet |
| 38-7b | **Strahl und Zeitschritt:** der Strahl des Prüfstands (FL18 a, FL21 a), Filter des Strahls über Stärke und Druckanstieg (FL29 a), Skalarprodukte mit AVX | Töne wie im Prüfstand; höchstens 4,6 % der Echtzeit; Rate 48 oder 96 kHz nach Messung, **Haltepunkt** |
| 38-7c | **Kern:** Tafel mit Quellen je Wert, Vorlagen der Instrumente, laufende Anregung (*expression*, *breath*, *lip*, *pitch*, *vibrato*) | die Fabrik nimmt den Kern an; jede Linie ändert den Ton wie gemeint |
| 38-7d | **Geräusch und Schwankung** nach FL27 a und FL28 a, Saat je Vorkommen | Schranken aus 38-6 am Kern |
| 38-7e | **Stimmer** in `InstrumentMeasure`: Lippe, Zielen und Öffnung je Taste, pp und ff mit Geräusch und mehreren Saaten; Wächter „jede Taste spielt ihr Register“, Abdrücke, Messfall | Schwellen aus 38-1 am Kern, Rest als bekannte Abweichung mit Wert |
| 38-7f | **Abschluss:** Ausgabe bei 44,1 / 48 / 96 kHz, eng unter beiden Compilern, Modul-Doku, Journal, Quellpaket | Prüfungen grün |

Spielweisen bleiben bei 38-8.

## 3. Was vor dem Kern bekannt war

Was davon geblieben ist, steht in [§4 des Berichts](2027-01-01_S331_kern_jetpipe.md).

- H3 bis H5 sind an der Querflöte beim gleichen Pegel 7 bis 15 dB zu stark (bekannte Abweichung bis zum Kern, FL24 a). Ein Teil davon
  war im pp ein Fehler im Filter des Prüfstands (2 bis 6 dB, [Bericht](2027-01-01_S331_rohr_und_strahl.md) §3). 38-7e misst das am Kern neu.
- Die Shakuhachi verfehlt FL13 im mf: 65 statt 85 % in 150 ms.
- Die Querflöte kippt im pp bei einzelnen Saaten (Tasten 77 bis 83).
- Die Pfeife spricht unter D♯3 langsamer an als FL13 verlangt (FL25 a).
- Der Prüfstand hält bei 48 kHz mf und ff der Querflöte; die übrigen Instrumente und das pp sind dort in 38-6 nicht gerechnet.
