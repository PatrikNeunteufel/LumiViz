# Proben S225 — Verlust direkt angepasst (VF1 a), Kette bis 0,3 Cent (CE1 a)

> **Version:** 1.0.0  
> **Datum:** 2026-11-29 (Session 225)  
> **Typ:** Probe  
> **Entscheide:** `docs/audio/Instrumente_IC_Konzept.md` §6 (VF1 a, CE1 a)

Die Proben bis `wirkung` messen die Tafel vor VF1 a (Format 1 der `werte/zupf_umlauf.json`, zuletzt im Commit
`3bbf70dd`); gegen die Datei im Arbeitsbaum laufen sie nicht mehr. Zwischenstände (`*.pkl`) liegen nicht im Repo, die
Skripte schreiben sie neu.

| Datei | Was | Ergebnis |
|---|---|---|
| `survey` | Verlust der alten Tafel gegen die Saite, je Eintrag und Teilton | Grundton bis 14 % daneben |
| `gegen` | direkte Anpassung je Stelle aus dem alten Entwurf | der Entwurf war die Grenze, nicht die Ordnung 8 |
| `gebunden`, `gebunden2` | Anpassung je Saite gebunden über die Lage | Grad 3 genügt |
| `tafelneu` | die ganze Tafel direkt angepasst | Zahlen je Saite und Taste |
| `starts`, `wenige` | Starts je Stelle; Tasten mit wenigen Teiltönen | neun Starts, Zwischenstellen unter 64 Teiltönen |
| `wirkung` | Wirkung am Ton, nur der Betrag ersetzt | Harfe 25 / 45 / 48, Laute 39 / 43: 0,04–0,09 LU |
| `paare` | größte Laufzeit des Verlusts der neuen Tafel (verstecktes Paar aus Pol und Nullstelle, Harfe T90) | ≤ 6 % des Umlaufs an Harfe und Cembalo |
| `cent` (`.cpp`), `wirkung_cent`, `bass`, `zus` | die Kette bei 3 / 1 / 0,3 Cent und ihre Wirkung am Ton (Betrag und Phase ersetzt) | Grundlage von CE1 a; `wirkung_cent.txt` |

`wirkung_cent` schnitt zuerst bei 19 kHz ab, genau auf dem 20. Teilton von Cembalo 82: dort standen +14,9 LU, ein Artefakt.
Richtig (Schnitt 23,9 kHz) sind −0,06 LU.
