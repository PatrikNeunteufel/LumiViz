# Rechenzeit für acht Stimmen (36-9)

> **Stand:** 2026-12-29 (Session 322, Opus 5.6)  
> **Zweck:** Haltepunkt von 36-9: Was kosten acht gestrichene Stimmen gegen eine?  
> **Ergebnis:** Acht Stimmen kosten im Kern das 6,7- bis 8,5-Fache einer Stimme. Mit einem gemeinsamen Körper sind das 25 bis 51 % der Echtzeit auf einem Kern.

## 1 Messung

Messfall „InstrumentModels 36-9 ensemble: computing time of eight voices“ in `test_InstrumentModelsBow.cpp` (`LUMIVIZ_36_9_TIME=1`, für den Kontrabass dazu
`LUMIVIZ_EXTRA_BODIES`), Release-clang. Je Taste ein Ton von 2 s auf Anschlagstufe −4 dB mit Vibrato, Expression und Zufall. Die Streuung der Stimmen ist ein Platzhalter
in der Größe der Vorlage (±6 Cent, Einsatz 0 bis 40 ms), kein Entscheid. Gemessen sind der erste Halbton jeder Saite und die Oktave der höchsten.

Jeder Wert ist der kleinste aus drei Durchgängen. Die Tabellen zeigen den zweiten von zwei Läufen. Der erste lag meist höher, an der Viola im Einzelfall beim Doppelten: Der
Rechner stockte in beiden Läufen für je 2 bis 4 s (Taktprobe 1,0 ms in Ruhe, bis 8,9 ms beim Stocken). Ein Lauf dauert 4 bis 6 Minuten.

## 2 Zahlen

Prozent der Echtzeit auf einem Kern, Spanne über die fünf Tasten:

| | Violine | Viola | Cello | Kontrabass |
|---|---|---|---|---|
| Kern, eine Stimme | 2,9–3,4 | 2,7–3,4 | 2,8–4,0 | 2,8–3,9 |
| Kern, acht Stimmen | 21,7–25,1 | 21,9–25,2 | 22,6–32,2 | 23,0–31,6 |
| Ton mit Körper, eine Stimme | 3,6–4,7 | 6,4–7,0 | 6,2–7,7 | 16,7–18,8 |
| **Ton, acht Stimmen, Kräfte vor dem Körper summiert** | **24,9–33,1** | **28,1–32,7** | **28,6–42,2** | **43,5–51,2** |
| Ton, acht Stimmen, jede einzeln durch den Körper | 30,7–42,2 | 53,3–60,4 | 50,0–63,4 | 135–163 |
| Kern, acht Stimmen auf acht Threads (Wartezeit) | 4,5–6,6 | 4,8–6,9 | 5,0–7,5 | 5,3–8,8 |

Unter voller Last, 15 Töne von 2 s mit je acht Stimmen auf 15 Threads (so viele nimmt die App), tiefste Saite:

| | Violine | Viola | Cello | Kontrabass |
|---|---|---|---|---|
| Wanduhr, Lauf 1 / Lauf 2 (s) | 1,56 / 1,22 | 1,80 / 1,73 | 2,42 / 2,10 | 3,50 / 3,80 |
| Sekunden Ton je Sekunde Rechnen (Lauf 2) | 24,5 | 17,3 | 14,3 | 7,9 |

## 3 Was daraus folgt

- **Die Stimmen selbst sind der Hauptteil.** Sie teilen keine Rechnung: Jede Saite hat ihren eigenen Zustand und ihre eigene Reibung.
- **Der Weg durch den Körper gehört einmal ans Ende.** Er ist linear. Haben Stimmen denselben Körper und denselben Hörort, ergibt die Summe der Kräfte denselben Ton wie
  die Summe der Töne. Am Kontrabass spart das zwei Drittel der Zeit. Jeder weitere Körper kostet eine Faltung mehr: 1 bis 4 % der Echtzeit, am Kontrabass 13 bis 16 %.
- **Unter voller Last kostet ein Ton das 1,8- bis 3,7-Fache** des Werts auf einem ruhigen Rechner.
- **Hochgerechnet, nicht gemessen:** Eine Minute Streichorchester (zwei Violinen, Viola, Cello, Kontrabass, je acht Stimmen, durchgehend ein Ton je Gruppe) braucht rund
  20 s auf 15 Threads, den Nachklang der Töne nicht gerechnet.

## 4 Reichweite

- Nur Einzelnoten auf einer Stufe (−4 dB); Tremolo, Pizzicato und gebundene Noten sind mit acht Stimmen nicht gemessen.
- Nur Rechenzeit. Wie viele Stimmen es klanglich braucht, ist nicht untersucht.
- Nur Release-clang.
