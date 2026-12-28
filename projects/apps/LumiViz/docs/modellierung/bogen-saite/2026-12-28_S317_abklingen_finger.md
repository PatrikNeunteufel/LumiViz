# Warum gezupfte Töne in der Rechnung zu lange klingen (BO7 a): der Finger

> **Datum:** 2026-12-28, Session 317 (Opus 5.6)  
> **Anlass:** Der Kipppunkt von BO7 a ([Saiten](2026-12-27_S313_saiten.md) §8) ist erreicht: mit Körper klingen gezupfte Iowa-Töne im
> Median mehr als den Faktor 1,5 schneller ab als gerechnet.  
> **Programme:** `proben/2026-12-28_S317_abklingen_*.py`, `…_finger_bogen.py`, `2026-12-26_S311_ziele_messung.cpp`,
> `2026-12-27_S316_wolf.cpp`  
> **Stand:** **BO17 a (Patrik S317) entschieden und gebaut** (`InstrumentModels` 0.69.0, `bow/BowedString`: `Finger`, `stoppedValues`).

## 1 Ergebnis

- **An gegriffenen Tönen fehlt der Verlust am Finger.** Bis S317 rechnete der Baustein das gegriffene Ende so verlustfrei wie den Sattel.
- Der Verlust hat die Form des inneren Verlusts der Saite: ein Zuschlag auf η_F von rund **3,7 · 10⁻³**, das Zwanzigfache des
  Werts der Saite. „η_F mal 3“ (Mansour 2016) ist dafür rund zehnmal zu klein.
- **An leeren Saiten ist ein fehlender Verlust nicht belegt.** Iowa zeigt einen, Percivals zehn Instrumente zeigen im Median keinen.

## 2 Die Messung stimmt

- Ein zweites Verfahren (Gerade zwischen 2 und 14 dB unter der Spitze, je Teilton) trifft bekannte Raten an künstlichen Tönen auf 0 bis 4 %.
- Die Stärke ändert nichts: gemessener durch gerechneten Verlust in pp / mf / ff an der Violine 4,3 / 4,2 / 4,5, am Cello 4,0 / 4,6 / 3,6.
  Es ist also kein Effekt großer Ausschläge.
- Grenze: Schwingt die Saite in zwei Richtungen mit verschiedenem Abklingen, misst das Verfahren eine Mischung. Derselbe Ton in anderer
  Stärke streut so, dass nur 65 % der Werte innerhalb des Faktors 1,5 liegen und 77 % innerhalb von 2. Besser kann kein Gesetz treffen.

## 3 Der Finger, ohne Körpermodell gemessen

Dieselbe Tonhöhe, einmal leer auf der höheren und einmal gegriffen auf der tieferen Saite: der Körper ist derselbe. Zusätzlicher Verlust
des gegriffenen Tons in dB je Umlauf, alle vier Instrumente, Median [90 %]:

| Teilton | 1 | 2 | 3–4 | 5–7 | 8–10 |
|---|---|---|---|---|---|
| gemessen | 0,18 [0,13–0,25] | 0,32 [−0,02–0,38] | 0,16 [0,00–0,29] | 0,81 [0,31–1,24] | 1,36 [0,59–2,82] |
| η_F + 3,7 · 10⁻³ | 0,12 | 0,25 | 0,43 | 0,74 | 1,1 |
| η_F + 6,0 · 10⁻³ | 0,19 | 0,38 | 0,67 | 1,2 | 1,7 |
| η_F mal 3 | 0,01 | 0,03 | 0,04 | 0,08 | 0,11 |

Beide Zuschläge liegen an den Teiltönen 3 und 4 über dem Bereich; der größere weiter.

## 4 Die leeren Saiten: zwei Quellen, zwei Antworten

| Rechnung durch Messung, leere Saiten | Violine | Viola | Cello | Kontrabass | alle |
|---|---|---|---|---|---|
| Iowa (Mikrofon, Finger zupft) | 0,51 | 0,35 | 0,41 | 0,29 | 0,39 |
| Percival 2013 Tab. 3.5 (Magnet an der Saite, Holzstab, 5 + 2 + 3 Instrumente) | 1,06 | 0,66 | 0,92 | — | 0,93 |

Ein Zuschlag, der Iowa trifft (η_F + 2,2 · 10⁻³ an allen Tönen), macht Percivals Saiten 2,4-mal zu kurz. Er wäre an die Iowa-Aufnahmen
angepasst, nicht an die Saite. Warum Iowa schneller abklingt, ist nicht geklärt (andere Saiten, Halten des Instruments, Zupfrichtung).
Percivals Teiltöne 1 am Cello (0,31) und 10 (0,58) klingen ebenfalls schneller ab als gerechnet.

## 5 Die Fassungen gegen alle Zielgrößen

„Lage“ ist das Verhältnis der Tonhöhe zur leeren Saite. Abklingen: Rechnung durch Messung (Median) und Anteil innerhalb des Faktors 2, an
5985 Teiltönen bis zum 24. Bogen: Kraft und Teiltonpegel gegen heute, Cello C / G / D und Violine D / A, β = 0,1, 0,1 m/s.

| Fassung | gegriffen, Iowa | leer, Iowa | kleinste Bogenkraft | Teiltöne 9–13 gestrichen |
|---|---|---|---|---|
| heute | 0,20, 19 % | 0,38, 33 % | 1 | 0 dB |
| η_F mal 3 am Finger (Mansour 2016) | 0,25, 22 % | 0,38, 33 % | × 1,00–1,05 | −0,1 bis −0,4 dB |
| Feder und Dämpfer (Percival 2013) | 0,44, 35 % | 0,38, 33 % | nicht gerechnet | nicht gerechnet |
| **Finger + 3,7 · 10⁻³ · Lage^0,52** | **0,74, 53 %** | 0,38, 33 % | × 1,26–1,36 | −2,2 bis −3,0 dB |
| Finger + 6,0 · 10⁻³ · Lage^0,39 | 1,01, 58 % | 0,38, 33 % | × 1,35–1,57 | −2,5 bis −4,6 dB |
| Finger + 3,7 · 10⁻³, alle Töne + 2,2 · 10⁻³ | 0,97, 58 % | 0,97, 58 % (Percival 2,4) | × 1,29–1,57 | −2,5 bis −4,7 dB |

- Je Instrument (gegriffen und leer zusammen) kommt der Zuschlag 3,7 · 10⁻³ auf 0,80 / 0,54 / 0,78 / 0,77 (Violine, Viola, Cello, Bass).
  **An der Viola bleibt der Abstand über dem Faktor 1,5.**
- **Der gestrichene Ton gegen Iowa:** Gleiche Tonhöhe, gegriffen minus leer, ist gemessen dunkler: Teiltöne 5–8 / 9–13 / 14–20 / 21–30 um
  −3,2 / −4,2 / −3,4 / −6,0 dB (38 Paare). Am Cello gemessen −3,3 / −5,2 / −5,7 / −6,2, gerechnet heute +0,4 / 0,0 / −2,4 / −1,8, mit
  3,7 · 10⁻³ −0,8 / −1,5 / −1,3 / −3,0, mit 6,0 · 10⁻³ −0,8 / −1,8 / −0,1 / −2,5. Der Zuschlag geht in den meisten Bändern in die richtige Richtung;
  den ganzen Unterschied erklärt er nicht. An der Violine ist die Messung uneinheitlich (9 Paare), daraus folgt nichts.
- **Der Wolfton am Cello bleibt.** Auf der C-Saite braucht G3 heute mehr als 3,2 N (kein Ton im gerechneten Bereich), mit jedem der
  Zuschläge 2 N gegen 0,8 N an G♯3. F♯3 steigt von 1,25 auf 2 N.
- Die Bogenkraft ist gerastert (Schritte von rund 1,5); die Faktoren sind Mittel über die Tasten.

## 6 Quellen

- Mansour 2016 S. 42: Der Finger dämpft bei Instrumenten ohne Bünde besonders stark, sein Abschluss ist fast rein resistiv. „η_F mal 3“
  ist dort ausdrücklich eine praktische Anpassung an Messungen von Saw 2010 (Diss. Cambridge, nicht vorhanden).
- Percival 2013 S. 90, Abb. 3.16 (Violine, G-Saite, erster Finger): Der gegriffene Ton fällt in 0,5 s um rund 50 bis 60 dB, die leere
  Saite um rund 25 bis 30 dB. Das zeigt dieselbe Größenordnung in einer zweiten Quelle. Percivals Dämpfer (30 N s/m) trifft Iowa nur zu 0,44.

## 7 Berichtigung

Im [Cellobericht](2026-12-27_S316_koerper_cello.md) §3 stand, der Finger trage nicht, weil die leeren Saiten denselben Abstand zeigen. Das
war falsch: Der Abstand ist an gegriffenen Tönen rund doppelt so groß (0,20 gegen 0,38), und der Vergleich bei gleicher Tonhöhe zeigt ihn
ohne Körpermodell.

## 8 Entscheid

✅ **BO17 a** (Patrik S317): An gegriffenen Tönen steigt η_F um 3,7 · 10⁻³ · Lage^0,52, für alle vier Instrumente gleich. Leere Saiten bleiben,
wie sie sind; ihr Rest gegen Iowa ist eine bekannte Abweichung. Verworfen: b (6,0 · 10⁻³ — schreibt den Rest, der auch an leeren Saiten
auftritt, dem Finger zu), c (dazu 2,2 · 10⁻³ an allen Tönen — macht Percivals leere Saiten 2,4-mal zu kurz), d (η_F mal 3 — rund zehnmal
zu klein). Kippt auf c, wenn eine zweite Aufnahmereihe leere Saiten so schnell abklingen lässt wie Iowa; auf b, wenn eine direkte Messung
des Fingers den größeren Wert zeigt.

**Gebaut:** Der Zuschlag gilt von selbst, sobald die Länge kürzer ist als die der leeren Saite. Die Bogenrechnung aus §5 kommt mit dem
gebauten Baustein an der C-Saite des Cellos Byte für Byte gleich heraus. Der Test misst den Zuschlag an der klingenden Saite, an allen
16 Saiten und drei Lagen, auf 3 % genau.

## 9 Offen

- Der Rest an leeren Saiten (§4) und der erste Teilton am Cello.
- Die Viola gegriffen (0,54).
