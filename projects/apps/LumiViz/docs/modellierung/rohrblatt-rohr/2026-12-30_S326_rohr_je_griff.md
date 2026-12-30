# Klasse 8, Rohrblatt: das Rohr je Griff (37-7a)

> **Sitzung:** S326 (2026-12-30), Opus 5.6; erster Schritt des [Teilplans des Kerns](2026-12-30_S326_teilplan_kern.md).  
> **Code:** `InstrumentModels/woodwind/Pipe.hpp`, `woodwind/Bores.hpp`, `common/Tube.hpp`; Test `test_InstrumentModelsPipe.cpp`.  
> **Ergebnis:** Das Rohr aller 191 Griffe steht als Baustein. 937 von 939 Tönen der Proben spielen im selben Register wie dort, zwei liegen am Rand. Der Haltepunkt zur
> Ladezeit greift nicht.

## 1. Was gebaut ist

- **`Pipe`** ist das Rohr eines Griffs, wie es das Blatt sieht: Druck aus der Vergangenheit und Durchgriff, dieselbe Schnittstelle wie bei Klasse 7. Die Bezugsmasse des
  Kegels (RO13 a) läuft als eigener Zustand mit.
- **Geteiltes Rohr (RO15 a)** bei Griffen auf der zweiten Resonanz: ein Zweitor bis zum obersten offenen Loch, das Loch mit Masse, Widerstand und Strahlverlust, darunter die
  Reflexion des Rests.
- **`playedBore`** ist die Bohrung vor dem Blatt: Rohrkanal bei Oboe und Fagott, 6 mm Kürzung bei der Klarinette, ohne das Ersatzvolumen des Blatts. Vorher stand das nur in der
  Probe.
- **Registerlöcher des Fagotts (RO16 a):** F♯3 bis G♯3 mit halb offenem oberstem Fingerloch, ab A3 mit dem Loch im S-Bogen. Das Fagott hat damit 20 Löcher.
  Das F4 rückt dadurch von +75 auf +81 Cent gegen die Stimmung der Bohrung; die Lippe gleicht es aus (§4).
- **`PipeSet`** rechnet die Filter eines Griffs beim ersten Gebrauch, einmal, von jedem Thread aus.

## 2. Gegen die ganze Bohrung

Alle Griffe, Resonanzen 1 bis 4 bis 1300 Hz, größte Abweichung von den Matrizen. Das Rohr ist an allen Griffen passiv.

| | erstes Register | zweites Register, Resonanzen 2 bis 4 | Ausgang gegen die Matrizen, größte Abweichung |
|---|---|---|---|
| Klarinette | 0,1 Cent, 0,1 % | 0,2 Cent, 2,0 % | 0,07 dB |
| Sopran | 0,2 Cent, 1,3 % | 1,0 Cent, 7,4 % | 0,09 dB |
| Alt | 1,5 Cent, 2,1 % | 1,1 Cent, 5,6 % | 0,11 dB |
| Tenor | 3,8 Cent, 5,2 % | 1,9 Cent, 6,7 % | 0,21 dB |
| Oboe | 0,5 Cent, 2,3 % | 0,6 Cent, 1,7 % | 0,11 dB |
| Fagott | 2,4 Cent, 5,6 % | 5,8 Cent, 9,3 % | 1,52 dB |

Der Ausgang ist an den Teiltönen bis 8 kHz im ersten Register verglichen. Im zweiten Register weicht die **erste** Resonanz weiter ab, bis 18 Cent und 25 % in der Höhe: Das kleine
Längsglied des Lochs fehlt, und sein Widerstand gilt für 400 Hz. Diese Resonanz soll das Registerloch gerade unterdrücken, gespielt wird die zweite.

## 3. Was gegenüber den Proben anders ist

1. **Fagott mit 4096 statt 2048 Takten (weicht von RO13 a ab).** Mit 2048 Takten liegen seine Resonanzen 2 bis 4 bis 15 Cent neben der Bohrung, und keine von 24 Bezugsmassen
   behebt das. Mit 4096 Takten, 0,50 statt 0,40 m und Faktor 1,4 sind es höchstens 3 Cent. Die anderen fünf bleiben bei 2048.
2. **Der Ausgang sitzt hinter dem Registerloch.** Die Proben rechneten den Schall aus dem Druck am Mundstück über die Matrizen des linearen Rohrs; diese kennen den Strahl im Loch nicht.
   Unterhalb des Lochs ist das Rohr linear, dort stimmt die Umrechnung. **Berichtigung zu 37-6:** Das C6 der Oboe war im f um 3,5 und im ff um 5,3 dB zu laut angegeben, einzelne hohe
   Töne des Fagotts um bis zu 2,5 dB. Die Dynamik im Median bleibt (Oboe 15,6 LU, Fagott 13,8 statt 13,7), an C6 sind es 8,5 LU.
3. **Der Schall des Registerlochs selbst fehlt.** Er ändert die Lautheit der gespielten Töne um höchstens 0,2 dB.
4. **Schritt im Kegel 4 statt 1 mm.** Die Resonanzen bewegen sich um höchstens 0,3 Cent, die Filter sind viermal so schnell gerechnet.
5. **Filter des Ausgangs mit 2048 statt 1024 Takten.** Mit 1024 lag die Klarinette bis 2,4 dB und das Fagott bis 15 dB daneben.

## 4. Die Töne der Proben

Dieselben Lippen und Drücke aus 37-5 und 37-6, 940 Töne. Mit den Filterlängen und dem Schritt der Proben gibt der Baustein dieselben 939 Töne im Register, im Median ohne Unterschied.
Mit den Werten aus §3 sind es 937:

| | Töne | Probe | Baustein | Tonhöhe, Median | Tonhöhe, größte |
|---|---|---|---|---|---|
| Klarinette | 165 | 165 | 165 | 0,00 Cent | 0,1 Cent |
| Sopran | 160 | 160 | 160 | 0,09 | 0,5 |
| Alt | 160 | 160 | 160 | 0,05 | 7,8 |
| Tenor | 160 | 159 | 159 | 0,03 | 0,3 |
| Oboe | 135 | 135 | 134 | 0,29 | 42 |
| Fagott | 160 | 160 | 159 | 0,91 | 72 |

**Die zwei fehlenden Töne** sind D5 der Oboe und C3 des Fagotts, beide im pp; sie schlagen in die Oktave um. Beide lagen schon in der Probe am Rand: Das C3 schlägt auch dort um, wenn der
Druck um 2 % steigt. Mit einem Zehntel des Wegs zur nächsten Stärke spielen beide wieder im Register. Die Lippen sind für das alte Rohr gesucht; der Stimmer (37-7f) sucht sie am Kern neu
und muss dabei Abstand vom Rand halten. Auch das C5 der Oboe im mf (42 Cent) lag in der Probe zwischen zwei Schwingungsformen.

## 5. Zeit

| | Tenor | Fagott |
|---|---|---|
| Filter eines Griffs, allein | 0,12 s (vorher 0,8–0,9) | 0,18 s |
| alle 32 Griffe auf dem Pool | 0,54 s | 0,89 s |
| Rechenzeit je Sekunde Ton, ganzes Rohr | 1,7 % | 3,0 % |
| Rechenzeit je Sekunde Ton, geteiltes Rohr | 3,0 % | **4,2 %** |

- **Haltepunkt 3 s:** nicht erreicht, selbst wenn ein Loop alle Griffe eines Instruments spielt.
- **Am Fagott wird die Rechenzeit knapp:** 4,2 % ohne das Blatt, die Grenze ist 4,6 %. Der Ausgang braucht den laufenden Takt nicht und lässt sich blockweise über die FFT falten; das gehört
  zu 37-7b.

## 6. Nachstellen

Die Vergleiche liefen mit `sweep`, `tip`, `speed` und `pipe` (lokal unter `.claude/handover/s326/pipe/`); `pipe` ist die Probe `2026-12-30_S325_lippentafel.cpp` mit dem Baustein als Rohr.
Die Proben aus 37-6 setzen Rohrkanal und Registerlöcher selbst und gelten für den Stand vor diesem Schritt (Commit `167a8c1b`): Mit der heutigen Bibliothek hätte das Fagott beides doppelt.
