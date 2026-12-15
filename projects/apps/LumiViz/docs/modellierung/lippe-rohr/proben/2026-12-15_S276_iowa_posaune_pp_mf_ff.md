# Tenorposaune pp / mf / ff je Ton — Iowa MIS 1997 (S276, Dynamiktafel des Blechs, 34m-10b)

Fortsetzung von `2026-12-15_S276_tu_posaune_pp_ff.md` (TU: pp und ff als Grenzen des Spielbaren, 32 dB im Tonraum des
Guilmant). Hier die gespielten Stufen pp, mf, ff einer zweiten Posaune (Freigabe Patrik DT1 a).

## Quelle

University of Iowa EMS, MIS „Pre-2012 › Brass › Tenor Trombone“ (1997, reflexionsarm, Neumann KM 84 in 5 ft, 16 bit /
44,1 kHz, mono), je Stärke vier Tonleiterstücke E2–C5; frei verwendbar („may be downloaded and used for any projects,
without restrictions“). Ablage `…\cmake\samples\Klasse 7 - Lippe-Rohr\Iowa_MIS_TenorTrombone_1997\` mit HERKUNFT,
LADELISTE, SHA256SUMS; Archiv `E:\archive\LumiViz\samples\…` geprüft.

## Messung

`2026-12-15_S276_iowa_posaune_pegel.py <ordner> <aus.tsv>`: Tonleiterstücke an der Hülle (50 ms) in Töne geteilt, ein
Stück ohne Pause dazwischen an der tiefsten Stelle der Hülle (pp C4–B4 bei 32,4 s); je Ton dasselbe Maß wie an der
TU-Datenbank (K-Bewertung, Momentary 0,4 s, `L_dauer` = Median bis 10 dB unter dem höchsten Wert). Die Tonhöhe je Ton
ist gegen die erwartete geprüft (Abweichungen von 1200 / 1900 Cent sind Oktav- und Quintgriffe der Schätzung, die Töne
liegen richtig). Das Rauschen zwischen den Tönen lässt sich nicht messen: die Pausen sind digital stumm.
Ergebnis `2026-12-15_S276_iowa_posaune_pegel.tsv`, Auswertung `2026-12-15_S276_iowa_posaune_auswerten.py`.

## Ergebnis

| | ff − mf | ff − pp | Lage mf (0 = pp, 1 = ff) |
|---|---|---|---|
| Median über die 33 Tasten 40–72 | 8,9 dB | 22,0 dB | 0,60 |
| Tasten des Guilmant, nach Dauer gewichtet | 9,0 dB | 23,1 dB | 0,61 |
| Tasten 66–72 | 6,6 … 8,7 dB | 16,6 … 19,0 dB | 0,53 … 0,62 |

Die Lage von mf zwischen pp und ff ist über den Umfang fast gleich (0,41 an Taste 40, sonst 0,53–0,66). Das gespielte
pp liegt rund 9 dB über dem „so leise wie möglich“ der TU (TU ff − pp im Guilmant 32,1 dB).

## Optionen der Tafel gegen diese Messung

`2026-12-15_S276_dynamiktafel_optionen.py` (Fehler je Taste gegen Iowa pp und mf, nach Dauer im Guilmant gewichtet;
Tasten ohne Messung — 34, 73 — von der nächsten gemessenen):

| Option | pp mittel / größter | mf mittel / größter |
|---|---|---|
| a je Taste aus Iowa | 0,0 / 0,0 dB | 0,0 / 0,0 dB |
| b eine Tafel (Iowa-Mittel: pp −23,1, p −16,1, mf −9,0, f −4,5) | 1,6 / 6,5 dB | 0,8 / 2,2 dB |
| c TU-Spanne mit der Lage von mf (pp −32,1, mf −12,5) | 9,0 / 15,5 dB | 3,5 / 5,6 dB |
| d Tafel des Flügels DY2 a (pp −18, p −14, mf −8, f −4) | 5,1 / 7,1 dB | 1,2 / 3,2 dB |

p und f sind in keiner Quelle gemessen; in a und b liegen sie in dB in der Mitte zwischen pp und mf bzw. mf und ff.
