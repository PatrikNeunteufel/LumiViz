# Abstrahlung und Körper des Cellos (36-5): gemessen und gebaut

> **Datum:** 2026-12-28 (Session 317, Opus 5.6)  
> **Stand:** gemessen und gebaut (`cello.lvinstbody`, BO14 a); der größte Sprung der Lautheit liegt in der Schätzung knapp über der Schwelle.
> Der Abfall der Violinen über 4 kHz ist neu gesetzt (BO12-2 a, §7)  
> **Programme:** `proben/2026-12-28_S317_tu_cello_export.m`, `…_cello_abstrahlung.py` (ohne Ecke), `…_cello_abstrahlung_ecke.py`,
> `…_cello_koerper_abstrahlung.py`, `…_iowa_hochton.py`, `…_cello_spruenge.py`, `…_cello_grundton.py`, `…_cello_mode97.py`,
> `…_koerper_liste.py` (Wolfton), `…_violine_abfall.py`

## 1 Daten

- **TU Berlin** (Weinzierl u. a., DOI 10.14279/depositonce-19858): Cello modern, 112 Einzeltöne C2 bis G6, pp und ff, schalltot, 32 Mikrofone.
  Geladen am 2026-12-28. Die daraus gerechnete Schallleistung trifft die Tabelle der TU im Median auf 0,001 dB, höchstens 0,72 dB daneben.
- **Iowa** (MIS 2012): schalltot, eine Stelle, pp / mf / ff, je Saite. **TinySOL:** mit Raum. Beide aus der Messung S311 (Teiltöne 1 bis 30).
- **„TU-Note“ im Kopf von S316 war falsch:** das ist ein Datensatz nur zur Violine.
- **Lizenz:** Nach G F-D1 b (Patrik) dient die TU-Datenbank nur zum Messen; nichts davon geht nach LumiViz, bis die Lizenz geklärt ist. An der
  Harfe (QL2 a) sind die Werte deshalb an einer freien Aufnahme gesetzt und die TU ist Gegenprobe.

## 2 Verfahren

Die Stegkraft der gestrichenen Saite ist ein Sägezahn, Teilton n hat die Stärke 1/n. Der Pegel plus 20 lg n zerfällt in eine Zahl je Ton, einen Wert
je Band und die **runde Ecke** der Saite, einen Verlauf über n. Bis n = 4 ist die Ecke null gesetzt; ohne diese Bedingung ließe sich eine
Neigung zwischen den drei Teilen verschieben.

Ohne die Ecke hängen die Bänder an der Spielstärke (Iowa pp gegen ff 7,3 dB), was keine Abstrahlung sein kann. In künstlichen Daten mit 5 dB
Streuung findet das Verfahren die Vorgabe auf 1,7 dB, wenn die Ecke bei n = 25 liegt. Liegt sie bei n = 8, verfehlt es sie oben um 2 bis 6 dB.
**Es trägt also im ff, nicht im pp.**

## 3 Ergebnis

dB gegen das Mittel von 180 Hz bis 1,4 kHz, Ecke abgetrennt:

| Band ab, Hz | 60 | 90 | 125 | 180 | 250 | 350 | 500 | 700 | 1000 | 1400 | 2000 | 2800 | 4000 | 5600–8000 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **Iowa ff** | −19,5 | −0,3 | 1,1 | 1,5 | −0,7 | −0,6 | 0,8 | −0,9 | −0,1 | −0,6 | 2,8 | −3,2 | −7,2 | −9,1 |
| Fehler (Ziehung) | 2,0 | 0,9 | 0,7 | 0,9 | 0,6 | 0,5 | 0,4 | 0,4 | 0,4 | 0,5 | 0,6 | 0,7 | 0,9 | 1,0 |
| Iowa mf | −19,1 | 1,0 | 2,4 | 2,0 | −0,4 | −0,6 | 0,7 | −0,9 | −0,9 | −0,8 | 2,6 | −4,3 | −8,0 | −9,1 |
| **TU ff** | −21,7 | −3,3 | 1,1 | 0,2 | −0,1 | −0,4 | −0,8 | 1,2 | −0,1 | 0,6 | 2,8 | −1,9 | −6,5 | −9,5 |
| TinySOL ff | −14,1 | −1,1 | −3,2 | 3,3 | 0,8 | −1,9 | −2,9 | −1,7 | 2,3 | 3,3 | 4,3 | −0,3 | −2,5 | −1,6 |

- **Iowa ff und TU ff stimmen von 90 Hz bis 4 kHz auf 1,4 dB (rms) überein, höchstens 3,0 dB daneben** (90 bis 125 Hz). Es sind zwei verschiedene
  Celli, einmal eine Stelle, einmal 32. TinySOL liegt 2,5 dB daneben, dort klingt der Raum mit.
- Die Abstrahlung ist bis 2,8 kHz fast eben, fällt darüber und bricht unter 90 Hz um rund 20 dB ein.
- **Eine Zahl bleibt frei:** der Betrag in Pa/N. Er hängt an Bogentempo durch Bogenstelle (v/β), das keine Aufnahme nennt.

## 4 Am Körper von Mansour

Sägezahn gleicher Stegkraft, Tasten 36 bis 81, K-gewichtet, 16 Hörorte, sechs Ziehungen; Mittel (schlechteste). Schwelle BO2 a: 15 / 12 / 3 LU.

| Kurve | Spanne | größter Sprung | mittlerer Sprung | je Oktave |
|---|---|---|---|---|
| **Iowa ff** | 12,8 (13,2) | 12,0 (13,0) | 2,2 (2,5) | +1,1 |
| TU ff | 12,4 (13,2) | 10,0 (10,7) | 2,1 (2,3) | +1,4 |
| TinySOL ff | 11,7 (12,6) | 10,6 (11,7) | 1,9 (2,1) | +1,4 |
| Iowa ff, Saite mit runder Ecke | 15,3 (16,2) | 14,1 (15,5) | 2,5 (2,8) | +1,6 |
| TU ff, Saite mit runder Ecke | 15,1 (16,2) | 11,8 (13,1) | 2,4 (2,6) | +1,8 |

- **Der größte Sprung liegt mit Iowa ff an der Grenze**, mit runder Ecke darüber. Bei Iowa ff ist Taste 38 am leisesten und 43 am lautesten: Der Grundton von 43
  (98 Hz) trifft die Mode bei 97 Hz, der von 38 (73 Hz) liegt unter Mansours Messbereich (ab 90 Hz).
- Es ist eine Schätzung ohne Rückwirkung auf die Saite und ohne Bogenführung. Es entscheidet das Modell mit Bogen (36-7).
- **Energie:** Stellt man den Betrag so hoch, dass kein Punkt mehr abstrahlt, als hineingeht, werden zwischen 180 Hz und 2 kHz 4 bis 10 % der Leistung
  Schall, bei 90 bis 180 Hz 45 bis 71 %. Die TU-Töne im ff ergeben mit v/β = 4 m/s dort 10 bis 23 % und 45 bis 85 %. Das passt in der
  Größenordnung; v/β ist angenommen.

## 5 Entscheid und Körper

**BO14 a (Patrik, S317):** Die Abstrahlung folgt je Band der Iowa-Kurve im ff mit abgetrennter Ecke. TU Berlin ist Gegenprobe. Der Betrag ist
so groß, dass kein Punkt mehr Leistung abstrahlt, als hineingeht. Über 8 kHz wird der Abfall beim Bau an den Iowa-Aufnahmen gemessen.
Verworfen: b, das Mittel aus Iowa und TU. Kippt auf b, wenn die Lizenz der TU geklärt wird, oder wenn der größte Sprung am fertigen Modell mit
Bogen über 12 LU bleibt und die TU-Kurve ihn behebt.

**Werte im Körper**, an den Iowa-Aufnahmen selbst zerlegt (bis 16 kHz statt bis Teilton 30), dB gegen 180 Hz bis 1,4 kHz:

| Band ab, Hz | 60 | 90 | 125 | 180 | 250 | 350 | 500 | 700 | 1000 | 1400 | 2000 | 2800 | 4000 | 5600 | 8000 | 10000 | 13000 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| **Iowa ff** | −19,8 | 0,0 | 1,5 | 1,7 | −0,6 | −0,8 | 0,7 | −1,0 | 0,0 | −0,1 | 3,9 | −2,1 | −6,3 | −7,3 | −4,6 | −6,3 | −8,0 |
| TU ff | −21,6 | −3,2 | 1,1 | 0,2 | −0,2 | −0,6 | −0,8 | 1,4 | 0,1 | 0,6 | 2,7 | −2,1 | −6,8 | −10,0 | −10,1 | −11,3 | −12,5 |

**Über 8 kHz liegt Iowa 4,5 bis 5,5 dB über der TU.** Ob das Cello, die eine Mikrofonstelle oder das Bogengeräusch die Ursache ist, trennt die
Messung nicht. Der Körper kann dort also zu hell sein.

`asset/loop/instrument_bodies/make_cello.py` schreibt `cello.lvinstbody`: 55 abgelesene Moden, 108 gezogene von 7,2 bis 10 kHz, darüber bis 20 kHz
der statistische Teil. Über 7 kHz ist der Steg nicht gemessen; die Dichte (61 Moden je 1,5 kHz) kommt aus Schleskes Zählung an einem Cello.

**Eine Mode ist geändert.** Die 55 Moden stammen von der Modellkurve der Abb. 2.13a. Bei 97 Hz ist diese schmaler und höher als die gemessene
Kurve. An der Messung angepasst (90 bis 105 Hz) wird aus Güte 78 und 5,46 kg Güte 35 und 4,02 kg; der Fehler sinkt von 2,7 auf 1,3 dB.

| Geprüft am Körper | Ergebnis |
|---|---|
| Wolfton, C-Saite, neben den Moden aus S316 | gleich: 190 und 196 Hz halten bis 3,2 N nicht, die Nachbarn halten |
| Energie | größter Anteil abgestrahlter Leistung 0,97 |
| Lautheit, Spanne / größter / mittlerer Sprung | **13,4 / 12,9 / 2,3 LU** (Schwelle 15 / 12 / 3) |
| dieselbe, zwölf Ziehungen der Vorzeichen | Spanne 12,2 bis 18,0, größter Sprung 11,6 bis 15,1 |
| mit der alten Mode bei 97 Hz | 16,2 / 15,8 / 2,3 LU |

- **Der größte Sprung verfehlt die Schwelle um 0,9 LU.** Er liegt zwischen Taste 38 und 43: der Grundton von G2 (98 Hz) trifft die Mode bei 97 Hz.
- An den Aufnahmen ist diese Spitze kleiner: die Abstrahlung bei 98 Hz liegt bei Iowa 5 bis 7 dB über dem Mittel, am Körper mit der alten
  Güte 14 dB, mit Güte 30 11 dB. Es sind andere Celli mit anderen Lagen der Mode.
- Die Ziehung ist nicht nach dem Ergebnis ausgesucht (Samen 1 wie an der Violine). Die Schätzung rechnet ohne Rückwirkung auf die Saite; es
  entscheidet 36-7.

## 6 Was offen bleibt

- Unter 90 Hz tragen nur 6 bis 12 Teiltöne den Wert, und die Mode bei 60 Hz liegt außerhalb von Mansours Messbereich.
- Welche Mode innerhalb eines Bandes wie stark abstrahlt, ist nicht gemessen; das wird wie an der Violine gezogen.
- **Älterer Fehler:** Das einseitige Spektrum der TU ist vor der Rücktransformation zu halbieren (Dokumentation Gl. 1). Die Proben aus S203, S207, S276
  und S279 tun das nicht, ihre Pegel liegen 6,02 dB zu hoch. Verhältnisse und Spannen ändert das nicht; ob irgendwo ein absoluter Wert
  verwendet ist, wurde nicht geprüft.

## 7 Violine über 4 kHz: BO12-2 a ersetzt BO12-1 a

**BO12-2 a (Patrik, S317):** Über 4 kHz fällt der letzte Wert nach dem Mittel aus TU-Note und Iowa im ff, die runde Ecke der Saite abgetrennt: um
3,7 / 7,2 / 10,9 / 14,5 / 17,2 dB bei 4–5, 5–6, 6–8, 8–10 und ab 10 kHz. Für die Kennzahlen aus TU-Note gilt QL1 a. Verworfen: b, nur Iowa (eine
Violine, eine Mikrofonstelle); c, die Werte aus BO12-1 a lassen (die Saite im Modell bringt ihre eigene Ecke mit). Kippt auf b, wenn QL1 a für
TU-Note nicht mehr gelten soll.

Bis dahin stammte der Abfall über 4 kHz in den drei Violinen aus einer Violine (TU-Note, CC BY-ND 4.0, im Register `shippable: false`), und die runde
Ecke der Saite war darin nicht abgetrennt. Gemessene Kennzahlen aus solchen Quellen hat QL1 a für IDMT und Iowa erlaubt. Beide Aufnahmen mit derselben Zerlegung, ff, dB gegen 3 bis 4 kHz:

| Band, kHz | 4–5 | 5–6 | 6–8 | 8–10 | 10–13 | 13–16 |
|---|---|---|---|---|---|---|
| BO12-1 a (bis S317) | −6,3 | −8,5 | −11,1 | −14,8 | −16,7 | −16,7 |
| TU-Note, Ecke abgetrennt | −5,4 | −7,0 | −9,5 | −11,5 | −12,1 | −11,0 |
| Iowa, Ecke abgetrennt | −1,9 | −7,4 | −12,2 | −17,5 | −22,2 | −23,8 |
| **Mittel der beiden** | −3,7 | −7,2 | −10,9 | −14,5 | −17,2 | −17,4 |

Ziehungsfehler 0,6 bis 1,0 dB. Die zwei Violinen weichen über 8 kHz um 6 bis 13 dB voneinander ab, Iowa ist dort dunkler — am Cello war es umgekehrt.
**Ab 6 kHz trifft das Mittel die bisherigen Werte auf 0,7 dB**, bei 4 bis 5 kHz liegt es 2,6 dB, bei 5 bis 6 kHz 1,3 dB höher. Lautheit, Spanne / größter / mittlerer Sprung:

| Körper | mit BO12-1 a | Mittel | Iowa |
|---|---|---|---|
| Stoppani | 13,3 / 5,4 / 1,3 | 13,2 / 5,5 / 1,3 | 13,2 / 5,6 / 1,3 |
| Levaggi | 13,8 / 8,8 / 1,7 | 13,8 / 8,7 / 1,6 | 13,8 / 8,6 / 1,6 |
| Klimke | 13,8 / 8,0 / 2,1 | 13,8 / 7,9 / 2,2 | 13,9 / 7,9 / 2,1 |

**Gebaut:** Stoppani 13,3 / 5,5 / 1,4, Levaggi 13,1 / 8,3 / 1,7, Klimke 14,2 / 8,0 / 2,1 LU; größter Anteil abgestrahlter Leistung 0,62 / 0,93 / 0,75.
Die Moden am Steg sind unverändert, neu ist nur die Abstrahlung. Diese Probe rechnet mit einem Rechen-Thread; die Zahlen weichen deshalb leicht von S315 §7 ab.

**Der Modalfit der Violinen hängt an der Zahl der Rechen-Threads von OpenBLAS:** Mit einem Thread findet er am Stoppani 98 statt 93 Moden. Mit
zwei, der Vorgabe des Skripts, sind alle drei Körper gleich wie im Repo. `make_violin.py` setzt die Zahl seit S317 fest.
