# Suche des Lautenbauplans (S231, VG1 b; LK1 a bis LK5 a)

Gerüst: `../2026-12-02_S231_laute_suche.py` (Aufruf und Zielgrößen dort). Basis: `make_laute_basis.py`, die eingefrorene
Kopie von `asset/loop/instrument_bodies/make_laute.py` zu Beginn der Suche.

| Suche | Schalter | Fassungen | Dauer | beste Schärfe |
|---|---|---|---|---|
| 1 | Holz frei (LK2 a) | 3328 | 53 min | 1,595 |
| 2 | `--holz-fest` (Kipppunkt von LK2 a) | 3328 | 57 min | 1,529 |
| 3 | `--holz-fest --rand` (LK4 a) | 3328 | 57 min | 1,524 |

Je Suche: `sucheN_verlauf.tsv` (Schärfe, dann alle Größen des Raums in der Reihenfolge von `RAUM`; Suche 1 und 2 ohne
`rand_lg_n`), `sucheN_beste.txt` (die beste Fassung als Komma-Liste für `fall`), `sucheN_ergebnis.txt` (Bericht der
besten Fassung mit bester Dämpfung und Güte der Luft).

**LK5 a:** die Fassung der dritten Suche wird der Bauplan der Laute (Konzept §6). Nachrechnen:

    python -X utf8 -B projects/apps/LumiViz/docs/modellierung/gezupfte-saite/proben/2026-12-02_S231_laute_suche.py fall <ordner> <Inhalt von suche3_beste.txt>

Proben an der besten Fassung der zweiten Suche: Drehfeder des Randes 10⁵ / 3·10⁴ N verschiebt die Moden auf
347 / 333 Hz (eingespannt 366 Hz); bei 10⁹ / 10¹⁰ N bleibt sie bei 358–359 Hz — der nachgiebige Rand geht nicht ganz in den
eingespannten über. Mit Dämpfung je Mode frei (statt α = b f + c) sinkt die Schärfe der dritten Fassung am Netz für 5 kHz
nur auf 1,37: Breiten 341 / 476 Hz und die Bänder 290–450 / 700–1000 Hz hängen am Modell, nicht an der Dämpfung.
