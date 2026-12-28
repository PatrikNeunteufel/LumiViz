# Gebundene Noten am Bogen (36-8b)

> **Datum:** 2026-12-28 (Session 321, Opus 5.6)  
> **Stand:** gebaut im Kern `bowedString`, am Kern gemessen, nicht gehört; in der App erst mit 36-8e  
> **Messung:** `*36-8b*` in `tests/reference/ReferenceTests/test_InstrumentModelsBow.cpp`; andere Zeiten mit `LUMIVIZ_BOW_SLUR=<Bogen s>,<Slide s je Halbton>`

## 1 Was der Kern tut

- **Ein Strich über die ganze Kette** (F-4 a). Der Bogen wechselt nur dort, wo die Haare enden; die Strichlänge zählt über alle Noten.
- ***Legato*:** Die Länge der Saite springt am Einsatz der Note (`BowedString::jumpTo`), die Saite klingt weiter.
- ***Slide*:** Der Finger gleitet gleichmäßig in Cent und kommt am Einsatz der Zielnote an, 25 ms je Halbton (**gesetzt**, stellbar geplant).
- **Der Bogen** geht mit Abstand, Kraft, Geschwindigkeit und Beschleunigung zu den gestimmten Werten der neuen Taste, in 30 ms (`slurTime`, **gesetzt**), beim *Slide*
  mindestens solange der Finger gleitet. Jede Note hat ihre eigene Anschlagstufe.
- **Die Saite:** die höchste, die alle Noten der Kette spielt. Verlangt der Auftrag eine Saite und spielt sie alle, gilt diese. Spielt keine Saite alle Noten, gilt die der ersten
  Note, und die unspielbaren entfallen; die App soll solche Ketten vorher trennen (36-8e).
- **Aufstrich:** derselbe Ton mit umgekehrtem Vorzeichen, Bit für Bit. Man hört keinen Unterschied (BO27 a).
- **Spielweise im Auftrag:** `ChainNote::bowStyle` (*Arco*, *Spiccato*, *Tremolo*, *Col legno*, *Pizzicato*). Der Kern liest sie erst ab 36-8d; bis dahin klingt alles *Arco*.

## 2 Messung

Je Instrument alle vier Saiten, zwölf Schritte von einem Halbton bis zur Oktave (auf und ab, auch von und zu leeren Saiten), Stufen −2, −8 und −14 dB. Gezählt sind nur
Übergänge, deren zwei Noten auch einzeln halten: 541 von 576 je Art. „Hält“: eine Gleitphase je Periode in über 90 % der zweiten Hälfte der zweiten Note. „In der Zeit“:
eingeschwungen in der Zeit, die BO4 a einem neuen Ansatz lässt.

| | *Legato* | | | | *Slide* | | | |
|---|---|---|---|---|---|---|---|---|
| | hält | in der Zeit | eingeschwungen, Median | Anstieg, größter | hält | in der Zeit | eingeschwungen, Median | Anstieg, größter |
| Violine | 122 / 122 | 109 | 13 ms | 1,9 dB | 122 / 122 | 116 | 0 ms | 0,7 dB |
| Viola | 140 / 140 | 122 | 30 ms | 2,3 dB | 140 / 140 | 138 | 0 ms | 1,3 dB |
| Cello | 136 / 137 | 112 | 40 ms | 1,0 dB | 137 / 137 | 130 | 0 ms | 0,8 dB |
| Kontrabass | 141 / 142 | 126 | 77 ms | 1,4 dB | 142 / 142 | 140 | 0 ms | 1,0 dB |

Es gibt keinen neuen Ansatz: Der Pegel steigt am Übergang höchstens 2,3 dB über die lautere der zwei Noten. **Er fällt beim *Legato* aber kurz ab**, umso mehr, je größer der
Sprung ist (Pegel über zwei Perioden, gegen die leisere Note):

| *Legato* | Halb- und Ganzton, Median | 90 % | größere Sprünge, Median | 90 % |
|---|---|---|---|---|
| Violine | 0,4 ab / 0,9 auf | 1,0 / 1,4 | 2,1 / 3,7 | 3,6 / 7,0 dB |
| Viola | 0,4 / 1,0 | 1,6 / 1,6 | 2,4 / 2,8 | 4,2 / 7,5 dB |
| Cello | 0,5 / 0,7 | 1,7 / 1,4 | 2,8 / 2,8 | 6,4 / 4,9 dB |
| Kontrabass | 0,7 / 0,9 | 1,6 / 1,4 | 3,2 / 2,1 | 4,7 / 4,8 dB |

Der *Slide* bleibt dabei im 90-%-Wert unter 1 dB. Am Weg des Bogens hängt der Einbruch nicht: Zwischen 2 und 200 ms ändert er sich im Median um höchstens 0,7 dB. Ab 100 ms schwingen
weniger Noten in der Zeit ein (Viola 122 bei 30 ms, 102 bei 100 ms, 83 bei 200 ms). Darum bleiben 30 ms. Vermutlich ist der Einbruch das neue Einschwingen der Saite nach dem Sprung der
Länge; geprüft ist das nicht, und eine Messung an einem gespielten *Legato* fehlt.

**Rechenzeit:** 16 gebundene Noten in 2 s, jede zweite ein *Slide*: 2,2 bis 3,0 % der Echtzeit, wie eine Einzelnote. **Einzelnoten:** Bit für Bit wie vorher
(`werte/bow_core.txt`, Wächter und Bogenwechsel aus 36-7 unverändert).

## 3 Grenzen

- Nichts gehört. Die Zeiten 25 ms je Halbton und 30 ms haben keine Quelle.
- Bekannt: Zwei Übergänge bei −2 dB halten nicht (Cello 50 → 48, Kontrabass 37 → 45, je auf der zweittiefsten Saite).
- Ein *Legato* über zwei Saiten gibt es nicht; ein Bogen, der beide Saiten streicht, gehört zu BO28 a.
- Der Kontrabass rechnet mit dem Körper, der nicht im Repo liegt.
