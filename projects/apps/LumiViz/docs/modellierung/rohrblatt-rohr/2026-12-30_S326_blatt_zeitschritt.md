# Klasse 8, Rohrblatt: Blatt und Zeitschritt (37-7b)

> **Sitzung:** S326 (2026-12-30), Opus 5.6; zweiter Schritt des [Teilplans des Kerns](2026-12-30_S326_teilplan_kern.md).  
> **Code:** `InstrumentModels/woodwind/Reed.hpp`, `common/StreamFir.hpp`, `woodwind/Pipe.hpp`; Test `test_InstrumentModelsReed.cpp`.  
> **Ergebnis:** Der Kern rechnet bei 96 kHz (**RO20 a**, Patrik S326; löst RO18 a ab), weil bei 48 kHz Spiegelungen über der Mithörschwelle liegen. Blatt, Rohr und Ausgang
> brauchen dabei höchstens 4,2 % der Echtzeit. 930 von 940 Tönen spielen in ihrem Register, gefordert waren 939 (bei 48 kHz: 932).

## 1. Was gebaut ist

- **Blatt unter der Lippe (`reedUnder`):** Masse, Dämpfung und Feder je Fläche, dazu der Anschlag an der Bahn als quadratischer Kontakt. Beim Doppelrohrblatt folgen Feder und Kontakt
  zusammen dem gemessenen Gesetz h = H · (1 − Δp / p_M)^1,5 (Grothe 2014, S. 85) auf 5 % von p_M. Fläche, Breite und Bahn stehen je Instrument in `woodwind/Bores`.
- **Zeitschritt (`ReedRun`):** Kontakt, Dämpfung und Zunge werden im selben Takt gelöst. Der Kontakt ist der Differenzenquotient seines Potentials und gibt dem Blatt nie Energie, auch
  nicht einem sehr leichten (nach Chatziioannou & van Walstijn 2015). In der Probe war er explizit.
- **Öffnung als Mittel über zwei Takte:** max(h, 0) hat beim Schließen einen Knick, seine Obertöne über der halben Rate spiegeln sich in den Hörbereich. Das Mittel senkt den Anteil
  zwischen den Teiltönen im Median um 15 dB.
- **Lange Filter in Blöcken (`StreamFir`):** die ersten 128 Takte als Skalarprodukt, der Rest über die FFT, ohne Verzögerung.
- **Ausgang (`soundOutside`):** faltet die Vorwärtswelle der ganzen Note über die FFT.

## 2. Rechenzeit

Anteil an der Echtzeit für den ganzen Ton mit Blatt und Ausgang, ein Kern, Release-clang, je eine Taste (ganzes / geteiltes Rohr):

| | 37-7a, ohne Blatt | 48 kHz | 96 kHz |
|---|---|---|---|
| Klarinette | – | 1,02 / 1,93 % | 1,88 / 4,12 % |
| Tenor | 1,7 / 3,0 % | 0,79 / 1,54 % | 1,80 / 3,67 % |
| Oboe | – | 0,92 / 1,91 % | 1,82 / 3,94 % |
| Fagott | 3,0 / 4,2 % | 0,83 / 1,88 % | 1,86 / 4,01 % |

Die Grenze ist 4,6 %. In drei Läufen streute der größte Wert bei 96 kHz zwischen 4,1 und 4,2 %. Der Zeitschritt braucht höchstens fünf Schritte nach Newton.

## 3. Die Töne der Proben

Dieselben Lippen und Drücke wie in 37-7a, Filter je Rate neu gerechnet:

| Töne im Register, von 940 | 48 kHz | 96 kHz | 192 kHz |
|---|---|---|---|
| Probe (Rohr und Blatt aus 37-5 und 37-6) | 939 | 935 | – |
| Baustein | 932 | 930 | 930 |

An den übrigen Tönen ändert sich gegen 37-7a im Median 0,05 Cent und 0,05 LU, an 95 % höchstens 0,7 Cent und 0,4 LU. Größter Wert ist 49 Cent.

**Acht Töne fehlen bei 48 kHz**, bei 96 kHz dazu Fagott F♯2 pp und Sopran G♯3 p:

| Ton | spielt stattdessen | Probe bei 96 kHz | anderer Ansatz (Baustein, 96 kHz) |
|---|---|---|---|
| Oboe C5 pp | nichts | ebenso | Zunge 0,5 bis 20 ms: nichts; Atem: Oktave |
| Oboe C♯5 pp | nichts | ebenso | Zunge: nichts; Atem: richtig |
| Oboe C♯5 p | Oktave | ebenso | Zunge 20 ms und Atem: richtig |
| Fagott C3 pp | Oktave | ebenso | Zunge 3 und 6 ms: richtig |
| Tenor A♯2 pp | Oktave | ebenso, auch bei 48 kHz | Zunge 0,5 und 3 ms: richtig |
| Sopran G♯3 pp | fünfter Teilton | spielt | Zunge 20 ms und Atem: richtig |
| Sopran G♯3 mf | fünfter Teilton | spielt | alle außer 2 ms: richtig |
| Oboe C6 ff | Oktave tiefer | spielt | immer die Oktave tiefer |

- **Vier Töne waren in der Probe nur wegen der groben Rate da:** Oboe C5 pp, C♯5 pp und p, Fagott C3 pp. Bei 96 kHz verliert auch die Probe sie.
- **An sechs Tönen entscheidet der Ansatz.** Lippe und Druck lassen zwei Schwingungen zu, und die Zunge wählt. Das ist Sache von 37-7c (Ansatz mit dem Atem) und des Stimmers
  (37-7f), der Lippe und Druck am Kern neu sucht.
- **Zwei Töne brauchen eine andere Lippe:** Oboe C5 pp spielt ab knapp dem halben Weg zur Lippe von A♯4, Oboe C6 ff mit keiner geprüften.
- **Schwer für den Stimmer:** Für Oboe C6 ff, Tenor A♯2 pp und Sopran G♯3 pp hält unter 30 bis 46 Lippen und Drücken in der Nähe keine auch bei ±2 % Druck. Bei den anderen fünf
  genügen 10 bis 45 % des Wegs zu einer Nachbarlippe oder 5 % mehr oder weniger Druck.
- Andere Raten verlieren am Rand einzelne andere Töne (96 kHz: Fagott F♯2 pp, Sopran G♯3 p). Der Stimmer muss Abstand vom Rand halten, bei jeder Rate.

## 4. Spiegelungen (Kipppunkt von RO18 a)

Gemessen ist die Energie zwischen den Teiltönen je Frequenzgruppe gegen die Mithörschwelle der Teiltöne (Ausbreitung nach Schroeder 1979, Abstand nach Johnston 1988, Ruhehörschwelle nach
Terhardt, ganzer Ton bei 75 dB SPL). Das ist ein Rechenmodell der Hörbarkeit, kein Hörtest.

| | 48 kHz, Öffnung wie in der Probe | 48 kHz, gebaut | 96 kHz, gebaut |
|---|---|---|---|
| Töne über der Schwelle, bei 96 kHz darunter | 102 | 35 | 0 |
| davon über +5 dB | 16 | 9 | 0 |

- Die Zuordnung ist belegt: Am G♯4 des Alts im pp passen die stärksten Anteile (6173, 6583, 7406 Hz) auf die an 48 kHz gespiegelten Teiltöne 249, 250 und 252.
- Am stärksten betroffen: Alt G♯4 pp (+26 dB), Alt F4 p (+19), Fagott D♯4 ff (+16), Fagott B2 mf (+14), Sopran D♯6 pp (+11), Sopran G♯4 p (+10). Bei 96 kHz liegen dieselben
  Töne unter der Schwelle.
- **Kein Fehler der Rate sind 69 weitere Töne**, die bei beiden Raten über der Schwelle liegen: Sie schwingen unruhig oder mit Unterschwingungen (Alt C♯3 schwebt, Oboe C6 mf und f
  trägt die halbe Frequenz). Auch das ist für 37-7c und den Stimmer.

Damit ist der Kipppunkt von RO18 a erreicht. Die Schätzung zum Aufwand bei 96 kHz im Teilplan §2 (6 und 10 %) gilt nicht mehr, weil die Filter jetzt in Blöcken rechnen.

**✅ RO20 a** (Patrik S326): Der Kern rechnet fest bei 96 kHz, die App setzt den Ton mit dem `Resampler` um. Kippt, wenn der fertige Kern mit laufender Anregung und Atemgeräusch
über 4,6 % der Echtzeit braucht und sich das nicht einsparen lässt. Verworfen: b (48 kHz mit den 35 Tönen als bekannter Abweichung).

## 5. Nachstellen

Die Vergleiche liefen mit `reed` und `speed2` (lokal unter `.claude/handover/s326/pipe/`); `reed` ist die Probe `2026-12-30_S325_lippentafel.cpp` mit Rohr und Blatt der Bibliothek, `RATE`
setzt die Rate, `RELEASE` die Zeit der Zunge. Für §6 `sweep <instrument>` und `load`.

## 6. Das Rohr bei 96 kHz

**Ladezeit:** Der Haltepunkt von 3 s aus 37-7a greift nicht. Alle Griffe eines Instruments auf dem Pool: Klarinette 0,40 s, Oboe 0,62, Sopran 0,68, Alt 0,89, Tenor 1,31,
Fagott 2,33 s. Ein Griff allein braucht 0,09 bis 0,46 s.

**Gegen die ganze Bohrung,** alle Griffe wie in 37-7a §2, größte Abweichung:

| | erstes Register, Resonanzen 1 bis 4 | zweites Register, gespielte Resonanz 2: 48 kHz | 96 kHz |
|---|---|---|---|
| Klarinette | 0,1 Cent, 0,1 % | 0,2 Cent, 1,8 % | 0,2 Cent, 1,7 % |
| Sopran | 0,2 Cent, 1,2 % | 1,0 Cent, 7,4 % | 2,3 Cent, **14,1 %** |
| Alt | 1,5 Cent, 2,0 % | 0,9 Cent, 5,6 % | 2,5 Cent, **15,8 %** |
| Tenor | 3,8 Cent, 5,2 % | 0,8 Cent, 6,7 % | 1,0 Cent, 5,8 % |
| Oboe | 0,8 Cent, 1,9 % | 0,6 Cent, 1,7 % | 0,9 Cent, 2,2 % |
| Fagott | 2,7 Cent, 8,2 % | 3,4 Cent, 9,3 % | 3,4 Cent, 6,8 % |

- Das Rohr bleibt an allen Griffen passiv, der Ausgang so genau wie bei 48 kHz (höchstens 1,6 dB am Fagott, sonst 0,2 dB).
- ✅ **Behoben in 37-7c** ([Bericht §1](2026-12-30_S326_klangfarbe_ansatz.md)): **die Höhe der zweiten Resonanz an Sopran und Alt,** bis 16 % (1,3 dB) neben der Bohrung. Bei 192 kHz sind es −8 und −16,5 %, das Vorzeichen wechselt also mit der Rate.
  Ausgeschlossen sind die Filterlängen, Lage und Größe der Bezugsmasse. Ursache war der Filterentwurf. Die Tabelle zeigt den Stand vor der Behebung.
- Am Fagott im ersten Register bringt ein doppelt so langes Filter die Höhe von 8,2 auf 5,0 %. Es bleibt bei der Länge, weil die Rechenzeit knapp ist.
