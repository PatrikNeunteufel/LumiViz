# Probe 34m-10h (S294): der Uebergang zwischen zwei gebundenen Noten am Kern `lipReed`, Messprotokoll

> **Sitzung:** LumiViz_Session294 (2026-12-20)  
> **Rechenweg:** `2026-12-20_S294_bindung_probe.cpp` (der Zeitschritt des Kerns fuer eine Kette aus zwei Noten, nachgestellt und erweitert; die Fassung
> `kern` Abtastwert fuer Abtastwert gleich `rechneBlechTonGesteuert`, groesste Abweichung 0), gebaut mit `2026-12-20_S294_bindung_bau.bat probe`;
> gestimmte Instrumente aus `werte/blech_ic.txt` (Rechenfassung 4), 48 kHz; Wechsel nach 1,5 s (Alphorn 2,5 s), je drei Staerken e = 0,2 / 0,5 / 0,9  
> **Auswertung:** `2026-12-20_S294_bindung_auswertung.py` (Masse im Kopf der Datei), nach Art des Uebergangs `2026-12-20_S294_bindung_arten.py`  
> **Je Lauf:** `2026-12-20_S294_bindung_laeufe_<runde>.md`; die Klaenge (float32) liegen nicht im Repo, sie sind in Sekunden neu gerechnet
> (`.claude/handover/s294/runde.ps1`, `runde3.ps1`)

## Runde 2 — Lippe und Blasdruck (alle Paare, Zug und Ventile wie der Kern heute)

- `kern` = der Kern, wie er ist (Lippe springt, Blasdruck der ersten Note bleibt, Zug mit zugMaxM / zugBewegungS, Ventile sofort)
- `p0` = Blasdruck in 200 ms auf den der zweiten Note, Mitte am Wechsel (Logie 2012 Abb. 4.3); Lippe springt
- `p8 / p30 / p80 / p150` = wie p0, die Lippe gleitet in 8 / 30 / 80 / 150 ms ab dem Wechsel
- `pdip` = wie p0, dazu sinkt der Blasdruck vor dem Wechsel um 20 % (140 ms, Logie Abb. 4.3 oben)

### trombone: Uebersicht je Fassung und Richtung (32 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB |
|---|---|---|---|---|---|---|---|---|
| p80 auf | 48 | 0 | -14.8 / -34.7 | 7 | 24 / 221 | 72 / 89 / 150 | 117 / 230 | +3.1 |
| p80 ab | 48 | 0 | -22.1 / -44.5 | 17 | 70 / 476 | 116 / 206 / 504 | 164 / 335 | +0.3 |
| p150 auf | 48 | 0 | -20.4 / -48.1 | 17 | 57 / 296 | 116 / 150 / 260 | 174 / 315 | +3.6 |
| p150 ab | 48 | 0 | -30.2 / -62.9 | 33 | 154 / 633 | 223 / 371 / 678 | 301 / 546 | +0.3 |
| pdip auf | 48 | 0 | -6.4 / -16.3 | 0 | 0 / 60 | 34 / 62 / 116 | 59 / 104 | +1.5 |
| pdip ab | 48 | 0 | -7.9 / -16.1 | 0 | 0 / 55 | 36 / 50 / 76 | 55 / 91 | +0.7 |
| p0 auf | 48 | 0 | -6.3 / -16.1 | 0 | 0 / 66 | 34 / 59 / 116 | 57 / 104 | +2.3 |
| p0 ab | 48 | 0 | -7.8 / -15.4 | 0 | 0 / 57 | 36 / 50 / 76 | 55 / 87 | +0.8 |
| p30 auf | 48 | 0 | -6.3 / -17.3 | 0 | 0 / 70 | 45 / 54 / 64 | 72 / 125 | +3.3 |
| p30 ab | 48 | 0 | -12.7 / -25.1 | 1 | 9 / 125 | 59 / 90 / 152 | 94 / 147 | +0.3 |
| p8 auf | 48 | 0 | -6.1 / -14.5 | 0 | 0 / 42 | 38 / 66 / 88 | 59 / 98 | +5.2 |
| p8 ab | 48 | 0 | -7.8 / -16.8 | 0 | 0 / 62 | 38 / 55 / 68 | 56 / 89 | +0.6 |
| kern auf | 48 | 0 | -7.7 / -16.8 | 0 | 0 / 76 | 35 / 62 / 82 | 55 / 160 | +2.4 |
| kern ab | 48 | 0 | -8.9 / -15.5 | 0 | 0 / 48 | 36 / 50 / 73 | 58 / 90 | +0.8 |

### trumpet: Uebersicht je Fassung und Richtung (24 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB |
|---|---|---|---|---|---|---|---|---|
| p80 auf | 36 | 0 | -1.4 / -17.9 | 0 | 0 / 25 | 60 / 72 / 84 | 52 / 78 | +8.9 |
| p80 ab | 36 | 0 | -5.5 / -38.0 | 1 | 0 / 79 | 75 / 93 / 120 | 72 / 109 | +7.8 |
| p150 auf | 36 | 0 | -2.1 / -17.2 | 0 | 0 / 21 | 111 / 127 / 136 | 102 / 132 | +8.9 |
| p150 ab | 36 | 0 | -6.7 / -57.1 | 3 | 0 / 159 | 133 / 176 / 202 | 137 / 192 | +7.8 |
| pdip auf | 36 | 0 | -1.3 / -4.2 | 0 | 0 / 0 | 10 / 23 / 33 | 0 / 15 | +9.4 |
| pdip ab | 36 | 0 | -0.6 / -3.4 | 0 | 0 / 0 | 10 / 14 / 23 | 0 / 14 | +7.5 |
| p0 auf | 36 | 0 | -0.3 / -4.6 | 0 | 0 / 0 | 11 / 23 / 33 | 0 / 15 | +8.9 |
| p0 ab | 36 | 0 | -0.5 / -3.7 | 0 | 0 / 0 | 10 / 14 / 23 | 0 / 14 | +7.4 |
| p30 auf | 36 | 0 | -0.4 / -9.4 | 0 | 0 / 0 | 25 / 30 / 41 | 16 / 38 | +8.9 |
| p30 ab | 36 | 0 | -2.1 / -15.4 | 0 | 0 / 14 | 31 / 44 / 49 | 22 / 53 | +7.7 |
| p8 auf | 36 | 0 | -0.3 / -7.3 | 0 | 0 / 0 | 14 / 28 / 37 | 2 / 22 | +8.9 |
| p8 ab | 36 | 0 | -0.8 / -4.5 | 0 | 0 / 0 | 12 / 20 / 25 | 2 / 20 | +7.5 |
| kern auf | 36 | 0 | -0.6 / -6.9 | 0 | 0 / 0 | 11 / 23 / 35 | 0 / 25 | +8.7 |
| kern ab | 36 | 0 | -0.6 / -3.6 | 0 | 0 / 0 | 10 / 14 / 23 | 0 / 11 | +7.6 |

### alphorn: Uebersicht je Fassung und Richtung (31 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB |
|---|---|---|---|---|---|---|---|---|
| p80 auf | 48 | 0 | -4.2 / -12.5 | 0 | 0 / 19 | 87 / 118 / 170 | 92 / 140 | +2.4 |
| p80 ab | 45 | 0 | -3.8 / -29.6 | 3 | 0 / 1095 | 84 / 110 / 1830 | 90 / 145 | +2.7 |
| p150 auf | 48 | 0 | -5.8 / -23.5 | 0 | 0 / 129 | 150 / 194 / 232 | 157 / 222 | +2.1 |
| p150 ab | 45 | 0 | -5.6 / -36.1 | 4 | 0 / 1048 | 146 / 203 / 1602 | 162 / 244 | +1.5 |
| pdip auf | 48 | 0 | -1.9 / -5.8 | 0 | 0 / 0 | 29 / 75 / 182 | 30 / 59 | +3.7 |
| pdip ab | 45 | 0 | -1.6 / -18.1 | 0 | 0 / 528 | 16 / 51 / 1172 | 0 / 29 | +3.4 |
| p0 auf | 48 | 0 | -1.5 / -6.2 | 0 | 0 / 0 | 28 / 74 / 186 | 30 / 56 | +3.2 |
| p0 ab | 45 | 0 | -1.2 / -18.7 | 0 | 0 / 549 | 14 / 51 / 1162 | 0 / 29 | +3.4 |
| p30 auf | 48 | 0 | -2.1 / -7.9 | 0 | 0 / 0 | 48 / 81 / 186 | 49 / 83 | +3.0 |
| p30 ab | 45 | 0 | -1.8 / -22.0 | 1 | 0 / 762 | 36 / 66 / 1388 | 0 / 60 | +3.1 |
| p8 auf | 48 | 0 | -1.6 / -6.1 | 0 | 0 / 0 | 35 / 70 / 194 | 35 / 65 | +4.4 |
| p8 ab | 45 | 0 | -1.2 / -17.6 | 0 | 0 / 443 | 18 / 56 / 1064 | 0 / 38 | +3.4 |
| kern auf | 48 | 0 | -2.6 / -9.6 | 0 | 0 / 0 | 32 / 81 / 182 | 30 / 90 | +3.5 |
| kern ab | 45 | 0 | -1.1 / -19.6 | 0 | 0 / 975 | 14 / 53 / 1632 | 0 / 32 | +3.5 |

### Nach Art des Uebergangs

| Instrument | Art | Richtung | Fassung | Läufe | falscher Ton | Mulde Median / tiefste dB | Abriss | an Median / größte ms | Sprung größter dB |
|---|---|---|---|---|---|---|---|---|---|
| trombone | Lippe | ab | p80 | 24 | 0 | -27.9 / -44.5 | 15 | 177 / 504 | – |
| trombone | Lippe | ab | p0 | 24 | 0 | -8.8 / -13.2 | 0 | 40 / 76 | – |
| trombone | Lippe | ab | p30 | 24 | 0 | -15.8 / -25.1 | 1 | 74 / 152 | – |
| trombone | Lippe | ab | kern | 24 | 0 | -9.4 / -15.3 | 0 | 40 / 54 | – |
| trombone | Lippe | auf | p80 | 24 | 0 | -18.7 / -34.7 | 6 | 82 / 150 | – |
| trombone | Lippe | auf | p0 | 24 | 0 | -5.9 / -8.8 | 0 | 35 / 56 | – |
| trombone | Lippe | auf | p30 | 24 | 0 | -8.9 / -13.6 | 0 | 48 / 64 | – |
| trombone | Lippe | auf | kern | 24 | 0 | -7.1 / -10.9 | 0 | 36 / 64 | – |
| trombone | Zug | ab | p80 | 18 | 0 | -10.8 / -23.4 | 0 | 70 / 102 | – |
| trombone | Zug | ab | p0 | 18 | 0 | -3.8 / -15.2 | 0 | 26 / 68 | – |
| trombone | Zug | ab | p30 | 18 | 0 | -2.7 / -8.1 | 0 | 30 / 58 | – |
| trombone | Zug | ab | kern | 18 | 0 | -4.2 / -15.2 | 0 | 26 / 68 | – |
| trombone | Zug | auf | p80 | 18 | 0 | -2.4 / -4.4 | 0 | 46 / 72 | – |
| trombone | Zug | auf | p0 | 18 | 0 | -7.2 / -16.1 | 0 | 32 / 116 | – |
| trombone | Zug | auf | p30 | 18 | 0 | -1.3 / -4.6 | 0 | 30 / 52 | – |
| trombone | Zug | auf | kern | 18 | 0 | -7.4 / -16.8 | 0 | 32 / 82 | – |
| trombone | beides | ab | p80 | 6 | 0 | -23.1 / -27.2 | 2 | 116 / 138 | – |
| trombone | beides | ab | p0 | 6 | 0 | -11.5 / -15.4 | 0 | 42 / 51 | – |
| trombone | beides | ab | p30 | 6 | 0 | -18.4 / -21.2 | 0 | 62 / 72 | – |
| trombone | beides | ab | kern | 6 | 0 | -12.4 / -15.5 | 0 | 44 / 73 | – |
| trombone | beides | auf | p80 | 6 | 0 | -17.9 / -24.2 | 1 | 70 / 84 | – |
| trombone | beides | auf | p0 | 6 | 0 | -7.8 / -14.4 | 0 | 32 / 39 | – |
| trombone | beides | auf | p30 | 6 | 0 | -11.4 / -17.3 | 0 | 48 / 52 | – |
| trombone | beides | auf | kern | 6 | 0 | -9.1 / -15.5 | 0 | 33 / 39 | – |
| trumpet | Lippe | ab | p80 | 18 | 0 | -3.0 / -38.0 | 1 | 80 / 120 | – |
| trumpet | Lippe | ab | p0 | 18 | 0 | -0.9 / -3.3 | 0 | 10 / 23 | – |
| trumpet | Lippe | ab | p30 | 18 | 0 | -2.0 / -15.4 | 0 | 35 / 49 | – |
| trumpet | Lippe | ab | kern | 18 | 0 | -0.9 / -2.6 | 0 | 10 / 23 | – |
| trumpet | Lippe | auf | p80 | 18 | 0 | -4.2 / -17.9 | 0 | 66 / 84 | – |
| trumpet | Lippe | auf | p0 | 18 | 0 | -0.3 / -4.6 | 0 | 10 / 33 | – |
| trumpet | Lippe | auf | p30 | 18 | 0 | -0.6 / -9.4 | 0 | 28 / 41 | – |
| trumpet | Lippe | auf | kern | 18 | 0 | -0.6 / -6.9 | 0 | 12 / 35 | – |
| trumpet | Ventil | ab | p80 | 15 | 0 | -5.7 / -12.4 | 0 | 49 / 114 | – |
| trumpet | Ventil | ab | p0 | 15 | 0 | -0.3 / -3.7 | 0 | 8 / 11 | – |
| trumpet | Ventil | ab | p30 | 15 | 0 | -4.3 / -9.9 | 0 | 18 / 31 | – |
| trumpet | Ventil | ab | kern | 15 | 0 | -0.4 / -3.6 | 0 | 8 / 11 | – |
| trumpet | Ventil | auf | p80 | 15 | 0 | -0.1 / -1.1 | 0 | 47 / 61 | – |
| trumpet | Ventil | auf | p0 | 15 | 0 | -0.1 / -0.9 | 0 | 9 / 12 | – |
| trumpet | Ventil | auf | p30 | 15 | 0 | -0.1 / -0.8 | 0 | 21 / 27 | – |
| trumpet | Ventil | auf | kern | 15 | 0 | -0.2 / -0.8 | 0 | 9 / 12 | – |
| trumpet | beides | ab | p80 | 3 | 0 | -8.1 / -18.2 | 0 | 65 / 71 | – |
| trumpet | beides | ab | p0 | 3 | 0 | -0.5 / -1.7 | 0 | 13 / 13 | – |
| trumpet | beides | ab | p30 | 3 | 0 | -0.9 / -12.0 | 0 | 29 / 33 | – |
| trumpet | beides | ab | kern | 3 | 0 | -0.5 / -0.9 | 0 | 13 / 13 | – |
| trumpet | beides | auf | p80 | 3 | 0 | -6.5 / -10.0 | 0 | 55 / 55 | – |
| trumpet | beides | auf | p0 | 3 | 0 | -0.5 / -4.0 | 0 | 11 / 15 | – |
| trumpet | beides | auf | p30 | 3 | 0 | -5.4 / -9.1 | 0 | 23 / 25 | – |
| trumpet | beides | auf | kern | 3 | 0 | -0.8 / -6.5 | 0 | 11 / 15 | – |
| alphorn | 2. Naturton | ab | p80 | 3 | 0 | -28.4 / -29.6 | 3 | 1316 / 1830 | – |
| alphorn | 2. Naturton | ab | p0 | 3 | 0 | -17.8 / -18.7 | 0 | 894 / 1162 | – |
| alphorn | 2. Naturton | ab | p30 | 3 | 0 | -21.9 / -22.0 | 1 | 1034 / 1388 | – |
| alphorn | 2. Naturton | ab | kern | 3 | 0 | -18.4 / -19.6 | 0 | 980 / 1632 | – |
| alphorn | 2. Naturton | auf | p80 | 3 | 0 | -1.4 / -6.4 | 0 | 140 / 170 | – |
| alphorn | 2. Naturton | auf | p0 | 3 | 0 | -0.0 / -0.1 | 0 | 160 / 186 | – |
| alphorn | 2. Naturton | auf | p30 | 3 | 0 | -0.0 / -0.1 | 0 | 184 / 186 | – |
| alphorn | 2. Naturton | auf | kern | 3 | 0 | -0.1 / -0.1 | 0 | 158 / 182 | – |
| alphorn | Nachbar | ab | p80 | 33 | 0 | -3.7 / -14.5 | 0 | 82 / 129 | – |
| alphorn | Nachbar | ab | p0 | 33 | 0 | -1.2 / -4.7 | 0 | 14 / 56 | – |
| alphorn | Nachbar | ab | p30 | 33 | 0 | -1.7 / -7.9 | 0 | 34 / 70 | – |
| alphorn | Nachbar | ab | kern | 33 | 0 | -1.0 / -3.3 | 0 | 14 / 56 | – |
| alphorn | Nachbar | auf | p80 | 33 | 0 | -5.1 / -12.5 | 0 | 90 / 128 | – |
| alphorn | Nachbar | auf | p0 | 33 | 0 | -2.5 / -6.2 | 0 | 22 / 74 | – |
| alphorn | Nachbar | auf | p30 | 33 | 0 | -4.7 / -7.9 | 0 | 46 / 92 | – |
| alphorn | Nachbar | auf | kern | 33 | 0 | -3.3 / -9.6 | 0 | 25 / 74 | – |
| alphorn | Sprung | ab | p80 | 9 | 0 | -3.0 / -15.1 | 0 | 84 / 98 | – |
| alphorn | Sprung | ab | p0 | 9 | 0 | -1.1 / -3.5 | 0 | 12 / 16 | – |
| alphorn | Sprung | ab | p30 | 9 | 0 | -2.1 / -6.7 | 0 | 38 / 46 | – |
| alphorn | Sprung | ab | kern | 9 | 0 | -1.6 / -3.1 | 0 | 12 / 42 | – |
| alphorn | Sprung | auf | p80 | 12 | 0 | -2.6 / -9.3 | 0 | 83 / 90 | – |
| alphorn | Sprung | auf | p0 | 12 | 0 | -0.9 / -4.7 | 0 | 32 / 80 | – |
| alphorn | Sprung | auf | p30 | 12 | 0 | -0.6 / -3.5 | 0 | 48 / 84 | – |
| alphorn | Sprung | auf | kern | 12 | 0 | -2.0 / -7.1 | 0 | 36 / 100 | – |

## Runde 3 — Ventile der Trompete

- `p0` = wie Runde 2
- `v10 / v20 / v30 / v50` = die Zusatzlaenge der Ventile gleitet in 10 / 20 / 30 / 50 ms ab dem Wechsel

### trumpet: Uebersicht je Fassung und Richtung (24 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| p0 auf | 36 | 0 | -0.3 / -4.6 | 0 | 0 / 0 | 11 / 23 / 33 | 0 / 15 | +8.9 | +26.9 |
| p0 ab | 36 | 0 | -0.5 / -3.7 | 0 | 0 / 0 | 10 / 14 / 23 | 0 / 14 | +7.4 | +23.0 |
| v20 auf | 36 | 0 | -0.5 / -7.4 | 0 | 0 / 0 | 14 / 24 / 33 | 0 / 18 | +8.8 | +19.2 |
| v20 ab | 36 | 0 | -0.5 / -3.3 | 0 | 0 / 0 | 15 / 23 / 27 | 0 / 25 | +7.2 | +10.7 |
| v10 auf | 36 | 0 | -0.3 / -4.6 | 0 | 0 / 0 | 11 / 23 / 33 | 0 / 18 | +7.6 | +14.5 |
| v10 ab | 36 | 0 | -0.5 / -3.3 | 0 | 0 / 0 | 13 / 19 / 23 | 0 / 17 | +6.6 | +9.2 |
| v50 auf | 36 | 0 | -0.8 / -9.5 | 0 | 0 / 0 | 23 / 41 / 64 | 6 / 39 | +8.7 | +18.8 |
| v50 ab | 36 | 0 | -0.5 / -5.4 | 0 | 0 / 0 | 23 / 40 / 49 | 4 / 41 | +6.0 | +11.5 |
| v30 auf | 36 | 0 | -0.5 / -8.7 | 0 | 0 / 0 | 17 / 28 / 33 | 2 / 23 | +8.9 | +19.2 |
| v30 ab | 36 | 0 | -0.5 / -3.3 | 0 | 0 / 0 | 19 / 25 / 35 | 0 / 31 | +6.5 | +12.1 |

### Nach Art des Uebergangs

| Instrument | Art | Richtung | Fassung | Läufe | falscher Ton | Mulde Median / tiefste dB | Abriss | an Median / größte ms | Sprung größter dB |
|---|---|---|---|---|---|---|---|---|---|
| trumpet | Lippe | ab | p0 | 18 | 0 | -0.9 / -3.3 | 0 | 10 / 23 | +6.4 |
| trumpet | Lippe | ab | v20 | 18 | 0 | -0.9 / -3.3 | 0 | 10 / 23 | +6.4 |
| trumpet | Lippe | ab | v10 | 18 | 0 | -0.9 / -3.3 | 0 | 10 / 23 | +6.4 |
| trumpet | Lippe | ab | v50 | 18 | 0 | -0.9 / -3.3 | 0 | 10 / 23 | +6.4 |
| trumpet | Lippe | ab | v30 | 18 | 0 | -0.9 / -3.3 | 0 | 10 / 23 | +6.4 |
| trumpet | Lippe | auf | p0 | 18 | 0 | -0.3 / -4.6 | 0 | 10 / 33 | +11.9 |
| trumpet | Lippe | auf | v20 | 18 | 0 | -0.3 / -4.6 | 0 | 10 / 33 | +11.9 |
| trumpet | Lippe | auf | v10 | 18 | 0 | -0.3 / -4.6 | 0 | 10 / 33 | +11.9 |
| trumpet | Lippe | auf | v50 | 18 | 0 | -0.3 / -4.6 | 0 | 10 / 33 | +11.9 |
| trumpet | Lippe | auf | v30 | 18 | 0 | -0.3 / -4.6 | 0 | 10 / 33 | +11.9 |
| trumpet | Ventil | ab | p0 | 15 | 0 | -0.3 / -3.7 | 0 | 8 / 11 | +10.3 |
| trumpet | Ventil | ab | v20 | 15 | 0 | -0.3 / -1.8 | 0 | 16 / 20 | +10.4 |
| trumpet | Ventil | ab | v10 | 15 | 0 | -0.4 / -1.4 | 0 | 13 / 18 | +9.2 |
| trumpet | Ventil | ab | v50 | 15 | 0 | -0.3 / -2.6 | 0 | 36 / 40 | +10.2 |
| trumpet | Ventil | ab | v30 | 15 | 0 | -0.2 / -2.3 | 0 | 22 / 25 | +12.1 |
| trumpet | Ventil | auf | p0 | 15 | 0 | -0.1 / -0.9 | 0 | 9 / 12 | +26.9 |
| trumpet | Ventil | auf | v20 | 15 | 0 | -1.0 / -5.3 | 0 | 16 / 23 | +19.2 |
| trumpet | Ventil | auf | v10 | 15 | 0 | -0.1 / -3.5 | 0 | 11 / 17 | +14.5 |
| trumpet | Ventil | auf | v50 | 15 | 0 | -3.8 / -9.5 | 0 | 33 / 64 | +18.8 |
| trumpet | Ventil | auf | v30 | 15 | 0 | -2.5 / -6.2 | 0 | 21 / 28 | +19.2 |
| trumpet | beides | ab | p0 | 3 | 0 | -0.5 / -1.7 | 0 | 13 / 13 | +23.0 |
| trumpet | beides | ab | v20 | 3 | 0 | -0.5 / -2.6 | 0 | 27 / 27 | +10.7 |
| trumpet | beides | ab | v10 | 3 | 0 | -0.5 / -2.8 | 0 | 19 / 19 | +9.1 |
| trumpet | beides | ab | v50 | 3 | 0 | -0.6 / -5.4 | 0 | 47 / 49 | +11.5 |
| trumpet | beides | ab | v30 | 3 | 0 | -0.6 / -2.7 | 0 | 33 / 35 | +11.1 |
| trumpet | beides | auf | p0 | 3 | 0 | -0.5 / -4.0 | 0 | 11 / 15 | +10.8 |
| trumpet | beides | auf | v20 | 3 | 0 | -3.8 / -7.4 | 0 | 17 / 19 | +13.0 |
| trumpet | beides | auf | v10 | 3 | 0 | -0.6 / -3.7 | 0 | 15 / 19 | +10.7 |
| trumpet | beides | auf | v50 | 3 | 0 | -6.3 / -8.4 | 0 | 21 / 33 | +13.3 |
| trumpet | beides | auf | v30 | 3 | 0 | -6.1 / -8.7 | 0 | 17 / 17 | +13.3 |

## Runde 3 — Zug der Posaune mit der Zeit der Hand, weicher Stoss

- `p0` = wie Runde 2 (Zug des Kerns heute: die ganze Laenge in 50 ms)
- `g0 / g50 / g100` = der Zug laeuft T = 2 · √(Weg der Hand / 13 m/s²), davon 0 / 50 / 100 % vor dem Wechsel
- `g50s5 / g50s8 / g50s10` = g50, dazu sinkt der Blasdruck um 50 / 80 / 100 % (Mulde 60 ms, Mitte am Wechsel)
- `g50k10` = g50 mit 100 % ueber 30 ms; g100s8 = g100 mit 80 % (Mulde 60 ms, 45 ms vor dem Wechsel beginnend)

### trombone: Uebersicht je Fassung und Richtung (32 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| g50s8 auf | 48 | 0 | -16.5 / -30.5 | 7 | 57 / 181 | 36 / 86 / 204 | 119 / 206 | -2.7 | +2.8 |
| g50s8 ab | 48 | 0 | -20.1 / -30.0 | 12 | 66 / 186 | 64 / 132 / 184 | 122 / 184 | -2.9 | +1.3 |
| g50 auf | 48 | 0 | -6.8 / -18.7 | 0 | 0 / 75 | 36 / 95 / 114 | 62 / 142 | +1.7 | +7.0 |
| g50 ab | 48 | 0 | -8.9 / -21.6 | 0 | 0 / 112 | 42 / 108 / 134 | 54 / 119 | -0.3 | +1.5 |
| p0 auf | 48 | 0 | -6.3 / -16.1 | 0 | 0 / 66 | 34 / 59 / 116 | 57 / 104 | +2.3 | +7.0 |
| p0 ab | 48 | 0 | -7.8 / -15.4 | 0 | 0 / 57 | 36 / 50 / 76 | 55 / 87 | +0.8 | +3.9 |
| g0 auf | 48 | 0 | -7.0 / -51.0 | 9 | 0 / 420 | 63 / 385 / 688 | 84 / 472 | +1.6 | +7.2 |
| g0 ab | 48 | 0 | -9.0 / -40.3 | 7 | 0 / 408 | 80 / 281 / 436 | 71 / 298 | -0.1 | +4.1 |
| g100 auf | 48 | 0 | -6.6 / -32.3 | 5 | 0 / 235 | 31 / 50 / 208 | 55 / 105 | +1.9 | +6.4 |
| g100 ab | 48 | 0 | -9.5 / -44.8 | 5 | 0 / 361 | 40 / 62 / 278 | 67 / 127 | -0.2 | +0.8 |
| g50s5 auf | 48 | 0 | -12.4 / -25.4 | 1 | 12 / 136 | 35 / 89 / 100 | 85 / 159 | -1.2 | +4.2 |
| g50s5 ab | 48 | 0 | -15.2 / -29.1 | 3 | 36 / 145 | 49 / 114 / 142 | 87 / 141 | -1.6 | +1.4 |
| g50k10 auf | 48 | 0 | -12.7 / -23.6 | 0 | 18 / 143 | 35 / 75 / 80 | 92 / 171 | -1.2 | +3.6 |
| g50k10 ab | 48 | 0 | -19.1 / -30.4 | 5 | 57 / 171 | 67 / 121 / 198 | 106 / 173 | -1.5 | +1.5 |
| g50s10 auf | 48 | 0 | -19.1 / -32.7 | 16 | 76 / 217 | 38 / 111 / 238 | 131 / 216 | -3.4 | +2.4 |
| g50s10 ab | 48 | 0 | -22.4 / -32.5 | 24 | 84 / 237 | 69 / 141 / 236 | 132 / 223 | -3.6 | +0.8 |
| g100s8 auf | 48 | 0 | -14.1 / -38.1 | 11 | 34 / 256 | 22 / 53 / 236 | 89 / 192 | -2.7 | +2.2 |
| g100s8 ab | 48 | 0 | -18.7 / -48.1 | 15 | 66 / 419 | 43 / 104 / 354 | 105 / 205 | -2.0 | +0.4 |

### Nach Art des Uebergangs

| Instrument | Art | Richtung | Fassung | Läufe | falscher Ton | Mulde Median / tiefste dB | Abriss | an Median / größte ms | Sprung größter dB |
|---|---|---|---|---|---|---|---|---|---|
| trombone | Lippe | ab | g50s8 | 24 | 0 | -21.2 / -30.0 | 8 | 56 / 184 | +1.3 |
| trombone | Lippe | ab | g50 | 24 | 0 | -8.6 / -13.7 | 0 | 40 / 76 | +1.5 |
| trombone | Lippe | ab | p0 | 24 | 0 | -8.8 / -13.2 | 0 | 40 / 76 | +3.9 |
| trombone | Lippe | ab | g0 | 24 | 0 | -9.0 / -14.3 | 0 | 40 / 67 | +4.1 |
| trombone | Lippe | ab | g100 | 24 | 0 | -8.8 / -14.8 | 0 | 41 / 76 | +0.8 |
| trombone | Lippe | ab | g50s5 | 24 | 0 | -15.8 / -23.7 | 1 | 46 / 130 | +1.4 |
| trombone | Lippe | auf | g50s8 | 24 | 0 | -14.7 / -23.9 | 2 | 35 / 56 | +2.8 |
| trombone | Lippe | auf | g50 | 24 | 0 | -5.9 / -8.8 | 0 | 35 / 56 | +7.0 |
| trombone | Lippe | auf | p0 | 24 | 0 | -5.9 / -8.8 | 0 | 35 / 56 | +6.7 |
| trombone | Lippe | auf | g0 | 24 | 0 | -5.4 / -8.5 | 0 | 36 / 56 | +7.2 |
| trombone | Lippe | auf | g100 | 24 | 0 | -6.6 / -10.0 | 0 | 34 / 56 | +6.4 |
| trombone | Lippe | auf | g50s5 | 24 | 0 | -11.9 / -14.9 | 0 | 33 / 48 | +4.2 |
| trombone | Zug | ab | g50s8 | 18 | 0 | -15.9 / -25.9 | 3 | 80 / 158 | +0.3 |
| trombone | Zug | ab | g50 | 18 | 0 | -8.8 / -18.6 | 0 | 70 / 134 | +0.3 |
| trombone | Zug | ab | p0 | 18 | 0 | -3.8 / -15.2 | 0 | 26 / 68 | +2.2 |
| trombone | Zug | ab | g0 | 18 | 0 | -7.0 / -40.3 | 6 | 200 / 436 | -0.0 |
| trombone | Zug | ab | g100 | 18 | 0 | -12.0 / -44.8 | 5 | 43 / 278 | +0.1 |
| trombone | Zug | ab | g50s5 | 18 | 0 | -11.8 / -22.5 | 1 | 74 / 142 | +0.3 |
| trombone | Zug | auf | g50s8 | 18 | 0 | -19.6 / -27.7 | 3 | 58 / 204 | +0.5 |
| trombone | Zug | auf | g50 | 18 | 0 | -9.0 / -18.7 | 0 | 60 / 114 | +1.9 |
| trombone | Zug | auf | p0 | 18 | 0 | -7.2 / -16.1 | 0 | 32 / 116 | +7.0 |
| trombone | Zug | auf | g0 | 18 | 0 | -24.8 / -51.0 | 9 | 284 / 688 | +4.4 |
| trombone | Zug | auf | g100 | 18 | 0 | -4.3 / -32.3 | 3 | 3 / 208 | +0.3 |
| trombone | Zug | auf | g50s5 | 18 | 0 | -13.4 / -23.0 | 0 | 56 / 100 | -0.1 |
| trombone | beides | ab | g50s8 | 6 | 0 | -22.7 / -28.1 | 1 | 56 / 69 | -0.3 |
| trombone | beides | ab | g50 | 6 | 0 | -14.8 / -21.6 | 0 | 50 / 67 | -0.3 |
| trombone | beides | ab | p0 | 6 | 0 | -11.5 / -15.4 | 0 | 42 / 51 | -0.1 |
| trombone | beides | ab | g0 | 6 | 0 | -14.8 / -28.8 | 1 | 142 / 229 | -0.1 |
| trombone | beides | ab | g100 | 6 | 0 | -13.5 / -19.0 | 0 | 34 / 45 | -2.2 |
| trombone | beides | ab | g50s5 | 6 | 0 | -19.8 / -29.1 | 1 | 58 / 89 | -0.3 |
| trombone | beides | auf | g50s8 | 6 | 0 | -19.5 / -30.5 | 2 | 50 / 79 | -1.1 |
| trombone | beides | auf | g50 | 6 | 0 | -8.8 / -14.7 | 0 | 44 / 59 | -0.0 |
| trombone | beides | auf | p0 | 6 | 0 | -7.8 / -14.4 | 0 | 32 / 39 | -0.3 |
| trombone | beides | auf | g0 | 6 | 0 | -14.5 / -18.5 | 0 | 136 / 177 | +0.7 |
| trombone | beides | auf | g100 | 6 | 0 | -13.8 / -26.3 | 2 | 32 / 34 | -0.5 |
| trombone | beides | auf | g50s5 | 6 | 0 | -15.5 / -25.4 | 1 | 48 / 63 | -1.1 |

## Runde 4 — Posaune, weicher Stoss 30 %

- `g50s3` = g50 mit 30 % (Mulde 60 ms)

### trombone: Uebersicht je Fassung und Richtung (32 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| g50s3 auf | 48 | 0 | -9.6 / -21.0 | 0 | 0 / 109 | 36 / 93 / 102 | 77 / 146 | -0.1 | +5.0 |
| g50s3 ab | 48 | 0 | -12.0 / -25.5 | 0 | 10 / 130 | 45 / 110 / 142 | 72 / 134 | -0.9 | +0.4 |

## Runde 3 — Glissando der Posaune ueber den Zug

- `s150 / s300 / s600` = Zug, Lippe und Blasdruck gleiten in 150 / 300 / 600 ms und kommen am Wechsel an; der Zug bleibt auf dem Teilton der ersten Note (Laenge mal f1 / f2), die Lippe behaelt ihr Verhaeltnis zum Ton

### trombone: Uebersicht je Fassung und Richtung (12 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| s150 auf | 18 | 3 | 0.2 / -0.8 | 0 | 0 / 0 | 0 / 2 / 5 | 0 / 0 | -0.0 | +1.1 |
| s150 ab | 18 | 0 | -0.6 / -1.4 | 0 | 0 / 0 | 0 / 3 / 9 | 0 / 0 | -0.0 | +1.1 |
| s300 auf | 18 | 3 | -0.3 / -1.0 | 0 | 0 / 0 | 0 / 0 / 0 | 0 / 0 | -0.0 | -0.0 |
| s300 ab | 18 | 0 | -0.4 / -1.2 | 0 | 0 / 0 | 0 / 0 / 0 | 0 / 0 | -0.0 | +0.0 |
| s600 auf | 18 | 3 | -0.7 / -1.3 | 0 | 0 / 0 | 0 / 0 / 0 | 0 / 0 | -0.0 | +0.0 |
| s600 ab | 18 | 0 | -0.4 / -1.4 | 0 | 0 / 0 | 0 / 0 / 0 | 0 / 0 | -0.0 | +0.0 |

## Runde 3 — Lippenglissando an fester Bohrung

- `l300 / l600 / l1000` = Lippe und Blasdruck gleiten in 300 / 600 / 1000 ms und kommen am Wechsel an; Zug und Ventile wie der Kern

### trombone: Uebersicht je Fassung und Richtung (4 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| l600 auf | 6 | 0 | -20.0 / -30.6 | 3 | 80 / 458 | 15 / 69 / 106 | 157 / 674 | +0.3 | +0.7 |
| l600 ab | 6 | 0 | -26.7 / -40.8 | 4 | 269 / 632 | 309 / 932 / 1032 | 343 / 967 | -0.4 | +0.1 |
| l300 auf | 6 | 0 | -42.6 / -54.5 | 4 | 136 / 404 | 0 / 41 / 82 | 157 / 445 | -0.1 | -0.0 |
| l300 ab | 6 | 0 | -55.7 / -59.7 | 6 | 358 / 965 | 297 / 818 / 930 | 341 / 865 | -12.7 | -5.2 |
| l1000 auf | 6 | 0 | 2.0 / -10.9 | 0 | 0 / 317 | 0 / 55 / 66 | 0 / 776 | +0.2 | +0.2 |
| l1000 ab | 6 | 0 | -8.0 / -30.5 | 2 | 6 / 642 | 87 / 915 / 1032 | 136 / 962 | +0.1 | +0.3 |

### trumpet: Uebersicht je Fassung und Richtung (4 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| l600 auf | 6 | 0 | 0.4 / -0.5 | 0 | 0 / 0 | 0 / 0 / 0 | 0 / 0 | +0.0 | +0.1 |
| l600 ab | 6 | 0 | -1.1 / -18.0 | 0 | 0 / 25 | 0 / 0 / 0 | 0 / 0 | -3.6 | +1.0 |
| l300 auf | 6 | 0 | 1.3 / -3.0 | 0 | 0 / 0 | 0 / 0 / 0 | 0 / 0 | +0.0 | +0.3 |
| l300 ab | 6 | 0 | -12.0 / -18.4 | 0 | 6 / 42 | 0 / 0 / 0 | 0 / 6 | -4.6 | -2.3 |
| l1000 auf | 6 | 0 | -0.4 / -0.5 | 0 | 0 / 0 | 0 / 0 / 0 | 0 / 0 | +0.0 | +0.0 |
| l1000 ab | 6 | 0 | -0.6 / -0.7 | 0 | 0 / 0 | 0 / 0 / 0 | 0 / 0 | -2.9 | -0.9 |

### alphorn: Uebersicht je Fassung und Richtung (8 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| l600 auf | 12 | 0 | -2.7 / -9.5 | 0 | 0 / 0 | 0 / 0 / 24 | 0 / 57 | +0.2 | +2.4 |
| l600 ab | 12 | 0 | -24.0 / -42.2 | 5 | 62 / 1250 | 5 / 1748 / 2144 | 83 / 2093 | -1.0 | -0.1 |
| l300 auf | 12 | 0 | -5.1 / -23.4 | 2 | 0 / 94 | 0 / 0 / 18 | 1 / 78 | +1.2 | +2.5 |
| l300 ab | 12 | 0 | -14.8 / -43.9 | 3 | 17 / 1214 | 6 / 1731 / 2024 | 40 / 1982 | -1.6 | -1.3 |
| l1000 auf | 12 | 0 | -0.5 / -5.9 | 0 | 0 / 0 | 0 / 0 / 22 | 0 / 13 | +0.2 | +3.9 |
| l1000 ab | 12 | 0 | -13.5 / -46.6 | 4 | 14 / 1250 | 0 / 607 / 2144 | 37 / 2167 | +0.1 | -0.6 |

## Runde 4 — weicher Stoss an der Trompete

- `b0` = p0 mit Ventilen in 20 ms
- `s3 / s5 / s8 / s10` = der Blasdruck sinkt um 30 / 50 / 80 / 100 % (Mulde 60 ms, Mitte am Wechsel)
- `k10` = 100 % ueber 30 ms

### trumpet: Uebersicht je Fassung und Richtung (24 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| s3 auf | 36 | 0 | -5.4 / -13.4 | 0 | 0 / 21 | 13 / 23 / 25 | 22 / 39 | +4.7 | +12.0 |
| s3 ab | 36 | 0 | -3.1 / -13.7 | 0 | 0 / 17 | 15 / 20 / 27 | 11 / 33 | +3.8 | +6.3 |
| s8 auf | 36 | 0 | -26.3 / -52.3 | 18 | 39 / 102 | 28 / 62 / 94 | 57 / 100 | +2.5 | +3.5 |
| s8 ab | 36 | 0 | -29.5 / -50.7 | 22 | 52 / 107 | 42 / 96 / 109 | 62 / 107 | +2.3 | +4.5 |
| s5 auf | 36 | 0 | -12.4 / -26.8 | 1 | 7 / 58 | 17 / 32 / 58 | 32 / 65 | +2.0 | +7.6 |
| s5 ab | 36 | 0 | -10.6 / -26.1 | 0 | 6 / 51 | 17 / 41 / 48 | 30 / 57 | +3.0 | +5.1 |
| b0 auf | 36 | 0 | -0.5 / -7.4 | 0 | 0 / 0 | 14 / 24 / 33 | 0 / 18 | +8.8 | +19.2 |
| b0 ab | 36 | 0 | -0.5 / -3.3 | 0 | 0 / 0 | 15 / 23 / 27 | 0 / 25 | +7.2 | +10.7 |
| s10 auf | 36 | 0 | -28.3 / -58.5 | 20 | 48 / 138 | 36 / 62 / 98 | 57 / 104 | +2.6 | +3.4 |
| s10 ab | 36 | 0 | -35.4 / -57.3 | 30 | 63 / 151 | 51 / 101 / 125 | 70 / 128 | +2.5 | +4.6 |
| k10 auf | 36 | 0 | -15.5 / -37.3 | 1 | 16 / 67 | 17 / 33 / 52 | 34 / 60 | +2.5 | +5.2 |
| k10 ab | 36 | 0 | -18.3 / -35.2 | 2 | 20 / 53 | 23 / 33 / 52 | 37 / 61 | +3.7 | +6.2 |

## Runde 4 — weicher Stoss am Alphorn

- wie an der Trompete

### alphorn: Uebersicht je Fassung und Richtung (31 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| b0 auf | 48 | 0 | -1.5 / -6.2 | 0 | 0 / 0 | 28 / 74 / 186 | 30 / 56 | +3.2 | +4.1 |
| b0 ab | 45 | 0 | -1.2 / -18.7 | 0 | 0 / 549 | 14 / 51 / 1162 | 0 / 29 | +3.4 | +5.9 |
| k10 auf | 48 | 0 | -8.8 / -15.7 | 0 | 0 / 45 | 21 / 59 / 172 | 46 / 89 | +3.2 | +5.7 |
| k10 ab | 45 | 0 | -11.7 / -26.2 | 2 | 7 / 1108 | 22 / 64 / 1714 | 41 / 120 | +2.0 | +2.0 |
| s5 auf | 48 | 0 | -10.3 / -26.1 | 0 | 2 / 65 | 31 / 61 / 182 | 54 / 98 | +2.8 | +4.8 |
| s5 ab | 45 | 0 | -9.3 / -23.4 | 2 | 0 / 912 | 23 / 53 / 1524 | 46 / 100 | +1.2 | +2.0 |
| s8 auf | 48 | 0 | -15.8 / -27.2 | 4 | 27 / 140 | 33 / 68 / 174 | 72 / 114 | +2.6 | +4.3 |
| s8 ab | 45 | 0 | -17.5 / -34.7 | 6 | 39 / 1165 | 30 / 73 / 1748 | 71 / 166 | +1.2 | +2.5 |
| s3 auf | 48 | 0 | -5.9 / -14.1 | 0 | 0 / 8 | 28 / 61 / 182 | 41 / 72 | +3.0 | +4.0 |
| s3 ab | 45 | 0 | -4.6 / -21.5 | 1 | 0 / 743 | 16 / 53 / 1332 | 32 / 66 | +1.0 | +3.7 |
| s10 auf | 48 | 0 | -16.9 / -26.7 | 1 | 31 / 83 | 30 / 54 / 168 | 62 / 109 | +2.3 | +3.6 |
| s10 ab | 45 | 0 | -20.7 / -34.8 | 8 | 41 / 1167 | 32 / 76 / 1876 | 72 / 176 | +1.4 | +2.3 |

## Runde 5 — der Kandidat fuer den Bau

- `kern` = der Kern, wie er ist
- `E` = Blasdruck in 200 ms (Mitte am Wechsel), Lippe springt, Ventile in 20 ms, Zug mit der Zeit der Hand (13 m/s², Mitte am Wechsel)
- `Eb10 / Eb20` = E, abwaerts gleitet die Lippe 10 / 20 ms je Teilton, den sie hinabgeht (Logie 2012 Abb. 4.4)
- `Ew3 / Ew5` = E mit weichem Stoss 30 / 50 % (Mulde 60 ms)

### trombone: Uebersicht je Fassung und Richtung (32 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| E auf | 48 | 0 | -6.8 / -18.7 | 0 | 0 / 75 | 36 / 95 / 114 | 62 / 142 | +1.7 | +7.0 |
| E ab | 48 | 0 | -8.9 / -21.6 | 0 | 0 / 112 | 42 / 108 / 134 | 54 / 119 | -0.3 | +1.5 |
| Eb10 auf | 48 | 0 | -6.8 / -18.7 | 0 | 0 / 75 | 36 / 95 / 114 | 62 / 142 | +1.7 | +7.0 |
| Eb10 ab | 48 | 0 | -10.9 / -20.7 | 0 | 2 / 112 | 48 / 108 / 134 | 68 / 124 | -0.3 | +0.3 |
| Eb20 auf | 48 | 0 | -6.8 / -18.7 | 0 | 0 / 75 | 36 / 95 / 114 | 62 / 142 | +1.7 | +7.0 |
| Eb20 ab | 48 | 0 | -12.6 / -43.0 | 4 | 16 / 292 | 65 / 114 / 206 | 86 / 160 | -0.3 | +0.3 |
| Ew5 auf | 48 | 0 | -12.4 / -25.4 | 1 | 12 / 136 | 35 / 89 / 100 | 85 / 159 | -1.2 | +4.2 |
| Ew5 ab | 48 | 0 | -15.2 / -29.1 | 3 | 36 / 145 | 49 / 114 / 142 | 87 / 141 | -1.6 | +1.4 |
| Ew3 auf | 48 | 0 | -9.6 / -21.0 | 0 | 0 / 109 | 36 / 93 / 102 | 77 / 146 | -0.1 | +5.0 |
| Ew3 ab | 48 | 0 | -12.0 / -25.5 | 0 | 10 / 130 | 45 / 110 / 142 | 72 / 134 | -0.9 | +0.4 |
| kern auf | 48 | 0 | -7.7 / -16.8 | 0 | 0 / 76 | 35 / 62 / 82 | 55 / 160 | +2.4 | +5.9 |
| kern ab | 48 | 0 | -8.9 / -15.5 | 0 | 0 / 48 | 36 / 50 / 73 | 58 / 90 | +0.8 | +3.4 |

### trumpet: Uebersicht je Fassung und Richtung (24 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| E auf | 36 | 0 | -0.5 / -7.4 | 0 | 0 / 0 | 14 / 24 / 33 | 0 / 18 | +8.8 | +19.2 |
| E ab | 36 | 0 | -0.5 / -3.3 | 0 | 0 / 0 | 15 / 23 / 27 | 0 / 25 | +7.2 | +10.7 |
| Eb10 auf | 36 | 0 | -0.5 / -7.4 | 0 | 0 / 0 | 14 / 24 / 33 | 0 / 18 | +8.8 | +19.2 |
| Eb10 ab | 36 | 0 | -0.5 / -8.9 | 0 | 0 / 0 | 19 / 27 / 41 | 3 / 34 | +7.3 | +10.4 |
| Eb20 auf | 36 | 0 | -0.5 / -7.4 | 0 | 0 / 0 | 14 / 24 / 33 | 0 / 18 | +8.8 | +19.2 |
| Eb20 ab | 36 | 0 | -0.7 / -22.2 | 0 | 0 / 30 | 25 / 41 / 49 | 15 / 43 | +7.2 | +10.4 |
| Ew5 auf | 36 | 0 | -12.4 / -26.8 | 1 | 7 / 58 | 17 / 32 / 58 | 32 / 65 | +2.0 | +7.6 |
| Ew5 ab | 36 | 0 | -10.6 / -26.1 | 0 | 6 / 51 | 17 / 41 / 48 | 30 / 57 | +3.0 | +5.1 |
| Ew3 auf | 36 | 0 | -5.4 / -13.4 | 0 | 0 / 21 | 13 / 23 / 25 | 22 / 39 | +4.7 | +12.0 |
| Ew3 ab | 36 | 0 | -3.1 / -13.7 | 0 | 0 / 17 | 15 / 20 / 27 | 11 / 33 | +3.8 | +6.3 |
| kern auf | 36 | 0 | -0.6 / -6.9 | 0 | 0 / 0 | 11 / 23 / 35 | 0 / 25 | +8.7 | +27.1 |
| kern ab | 36 | 0 | -0.6 / -3.6 | 0 | 0 / 0 | 10 / 14 / 23 | 0 / 11 | +7.6 | +22.6 |

### alphorn: Uebersicht je Fassung und Richtung (31 Paare mal 3 Staerken)

| Fassung | Laeufe | falscher Ton | Mulde Median / tiefste dB | Abriss (u-20 > 20 ms) | u-10 Median / groesste ms | an Median / 90 % / groesste ms | steht Median / 90 % ms | Spitze groesste dB | Sprung groesster dB |
|---|---|---|---|---|---|---|---|---|---|
| E auf | 48 | 0 | -1.5 / -6.2 | 0 | 0 / 0 | 28 / 74 / 186 | 30 / 56 | +3.2 | +4.1 |
| E ab | 45 | 0 | -1.2 / -18.7 | 0 | 0 / 549 | 14 / 51 / 1162 | 0 / 29 | +3.4 | +5.9 |
| Eb10 auf | 48 | 0 | -1.5 / -6.2 | 0 | 0 / 0 | 28 / 74 / 186 | 30 / 56 | +3.2 | +4.1 |
| Eb10 ab | 45 | 0 | -1.4 / -18.0 | 0 | 0 / 466 | 22 / 59 / 1074 | 0 / 40 | +3.4 | +2.5 |
| Eb20 auf | 48 | 0 | -1.5 / -6.2 | 0 | 0 / 0 | 28 / 74 / 186 | 30 / 56 | +3.2 | +4.1 |
| Eb20 ab | 45 | 0 | -1.6 / -18.9 | 0 | 0 / 592 | 28 / 89 / 1210 | 0 / 87 | +3.2 | +2.3 |
| Ew5 auf | 48 | 0 | -10.3 / -26.1 | 0 | 2 / 65 | 31 / 61 / 182 | 54 / 98 | +2.8 | +4.8 |
| Ew5 ab | 45 | 0 | -9.3 / -23.4 | 2 | 0 / 912 | 23 / 53 / 1524 | 46 / 100 | +1.2 | +2.0 |
| Ew3 auf | 48 | 0 | -5.9 / -14.1 | 0 | 0 / 8 | 28 / 61 / 182 | 41 / 72 | +3.0 | +4.0 |
| Ew3 ab | 45 | 0 | -4.6 / -21.5 | 1 | 0 / 743 | 16 / 53 / 1332 | 32 / 66 | +1.0 | +3.7 |
| kern auf | 48 | 0 | -2.6 / -9.6 | 0 | 0 / 0 | 32 / 81 / 182 | 30 / 90 | +3.5 | +6.1 |
| kern ab | 45 | 0 | -1.1 / -19.6 | 0 | 0 / 975 | 14 / 53 / 1632 | 0 / 32 | +3.5 | +2.4 |

### Nach Art des Uebergangs

| Instrument | Art | Richtung | Fassung | Läufe | falscher Ton | Mulde Median / tiefste dB | Abriss | an Median / größte ms | Sprung größter dB |
|---|---|---|---|---|---|---|---|---|---|
| trombone | Lippe | ab | E | 24 | 0 | -8.6 / -13.7 | 0 | 40 / 76 | +1.5 |
| trombone | Lippe | ab | Eb10 | 24 | 0 | -10.9 / -18.8 | 0 | 47 / 98 | +0.2 |
| trombone | Lippe | ab | Eb20 | 24 | 0 | -13.6 / -43.0 | 4 | 63 / 206 | -0.1 |
| trombone | Lippe | ab | Ew5 | 24 | 0 | -15.8 / -23.7 | 1 | 46 / 130 | +1.4 |
| trombone | Lippe | ab | Ew3 | 24 | 0 | -12.0 / -18.5 | 0 | 41 / 96 | +0.4 |
| trombone | Lippe | ab | kern | 24 | 0 | -9.4 / -15.3 | 0 | 40 / 54 | +3.4 |
| trombone | Lippe | auf | E | 24 | 0 | -5.9 / -8.8 | 0 | 35 / 56 | +7.0 |
| trombone | Lippe | auf | Eb10 | 24 | 0 | -5.9 / -8.8 | 0 | 35 / 56 | +7.0 |
| trombone | Lippe | auf | Eb20 | 24 | 0 | -5.9 / -8.8 | 0 | 35 / 56 | +7.0 |
| trombone | Lippe | auf | Ew5 | 24 | 0 | -11.9 / -14.9 | 0 | 33 / 48 | +4.2 |
| trombone | Lippe | auf | Ew3 | 24 | 0 | -9.3 / -11.1 | 0 | 33 / 54 | +5.0 |
| trombone | Lippe | auf | kern | 24 | 0 | -7.1 / -10.9 | 0 | 36 / 64 | +5.5 |
| trombone | Zug | ab | E | 18 | 0 | -8.8 / -18.6 | 0 | 70 / 134 | +0.3 |
| trombone | Zug | ab | Eb10 | 18 | 0 | -8.8 / -18.6 | 0 | 70 / 134 | +0.3 |
| trombone | Zug | ab | Eb20 | 18 | 0 | -8.8 / -18.6 | 0 | 70 / 134 | +0.3 |
| trombone | Zug | ab | Ew5 | 18 | 0 | -11.8 / -22.5 | 1 | 74 / 142 | +0.3 |
| trombone | Zug | ab | Ew3 | 18 | 0 | -10.4 / -20.7 | 0 | 72 / 142 | +0.3 |
| trombone | Zug | ab | kern | 18 | 0 | -4.2 / -15.2 | 0 | 26 / 68 | +2.6 |
| trombone | Zug | auf | E | 18 | 0 | -9.0 / -18.7 | 0 | 60 / 114 | +1.9 |
| trombone | Zug | auf | Eb10 | 18 | 0 | -9.0 / -18.7 | 0 | 60 / 114 | +1.9 |
| trombone | Zug | auf | Eb20 | 18 | 0 | -9.0 / -18.7 | 0 | 60 / 114 | +1.9 |
| trombone | Zug | auf | Ew5 | 18 | 0 | -13.4 / -23.0 | 0 | 56 / 100 | -0.1 |
| trombone | Zug | auf | Ew3 | 18 | 0 | -11.2 / -21.0 | 0 | 58 / 102 | -0.1 |
| trombone | Zug | auf | kern | 18 | 0 | -7.4 / -16.8 | 0 | 32 / 82 | +5.9 |
| trombone | beides | ab | E | 6 | 0 | -14.8 / -21.6 | 0 | 50 / 67 | -0.3 |
| trombone | beides | ab | Eb10 | 6 | 0 | -14.2 / -20.7 | 0 | 52 / 79 | -0.3 |
| trombone | beides | ab | Eb20 | 6 | 0 | -17.0 / -24.3 | 0 | 66 / 95 | -0.3 |
| trombone | beides | ab | Ew5 | 6 | 0 | -19.8 / -29.1 | 1 | 58 / 89 | -0.3 |
| trombone | beides | ab | Ew3 | 6 | 0 | -17.8 / -25.5 | 0 | 56 / 93 | -0.3 |
| trombone | beides | ab | kern | 6 | 0 | -12.4 / -15.5 | 0 | 44 / 73 | +0.5 |
| trombone | beides | auf | E | 6 | 0 | -8.8 / -14.7 | 0 | 44 / 59 | -0.0 |
| trombone | beides | auf | Eb10 | 6 | 0 | -8.8 / -14.7 | 0 | 44 / 59 | -0.0 |
| trombone | beides | auf | Eb20 | 6 | 0 | -8.8 / -14.7 | 0 | 44 / 59 | -0.0 |
| trombone | beides | auf | Ew5 | 6 | 0 | -15.5 / -25.4 | 1 | 48 / 63 | -1.1 |
| trombone | beides | auf | Ew3 | 6 | 0 | -12.4 / -19.0 | 0 | 46 / 63 | -1.1 |
| trombone | beides | auf | kern | 6 | 0 | -9.1 / -15.5 | 0 | 33 / 39 | +0.7 |
| trumpet | Lippe | ab | E | 18 | 0 | -0.9 / -3.3 | 0 | 10 / 23 | +6.4 |
| trumpet | Lippe | ab | Eb10 | 18 | 0 | -1.6 / -8.9 | 0 | 22 / 41 | +8.5 |
| trumpet | Lippe | ab | Eb20 | 18 | 0 | -2.1 / -22.2 | 0 | 30 / 49 | +7.0 |
| trumpet | Lippe | ab | Ew5 | 18 | 0 | -13.0 / -26.1 | 0 | 16 / 48 | +1.7 |
| trumpet | Lippe | ab | Ew3 | 18 | 0 | -3.2 / -13.7 | 0 | 12 / 24 | +2.8 |
| trumpet | Lippe | ab | kern | 18 | 0 | -0.9 / -2.6 | 0 | 10 / 23 | +6.5 |
| trumpet | Lippe | auf | E | 18 | 0 | -0.3 / -4.6 | 0 | 10 / 33 | +11.9 |
| trumpet | Lippe | auf | Eb10 | 18 | 0 | -0.3 / -4.6 | 0 | 10 / 33 | +11.9 |
| trumpet | Lippe | auf | Eb20 | 18 | 0 | -0.3 / -4.6 | 0 | 10 / 33 | +11.9 |
| trumpet | Lippe | auf | Ew5 | 18 | 0 | -13.2 / -26.8 | 0 | 14 / 58 | +1.0 |
| trumpet | Lippe | auf | Ew3 | 18 | 0 | -4.5 / -12.7 | 0 | 11 / 25 | +4.8 |
| trumpet | Lippe | auf | kern | 18 | 0 | -0.6 / -6.9 | 0 | 12 / 35 | +10.1 |
| trumpet | Ventil | ab | E | 15 | 0 | -0.3 / -1.8 | 0 | 16 / 20 | +10.4 |
| trumpet | Ventil | ab | Eb10 | 15 | 0 | -0.3 / -1.8 | 0 | 16 / 20 | +10.4 |
| trumpet | Ventil | ab | Eb20 | 15 | 0 | -0.3 / -1.8 | 0 | 16 / 20 | +10.4 |
| trumpet | Ventil | ab | Ew5 | 15 | 0 | -8.6 / -18.5 | 0 | 16 / 45 | +5.1 |
| trumpet | Ventil | ab | Ew3 | 15 | 0 | -2.3 / -8.0 | 0 | 15 / 19 | +6.3 |
| trumpet | Ventil | ab | kern | 15 | 0 | -0.4 / -3.6 | 0 | 8 / 11 | +9.8 |
| trumpet | Ventil | auf | E | 15 | 0 | -1.0 / -5.3 | 0 | 16 / 23 | +19.2 |
| trumpet | Ventil | auf | Eb10 | 15 | 0 | -1.0 / -5.3 | 0 | 16 / 23 | +19.2 |
| trumpet | Ventil | auf | Eb20 | 15 | 0 | -1.0 / -5.3 | 0 | 16 / 23 | +19.2 |
| trumpet | Ventil | auf | Ew5 | 15 | 0 | -11.4 / -17.9 | 0 | 17 / 34 | +7.6 |
| trumpet | Ventil | auf | Ew3 | 15 | 0 | -5.7 / -10.0 | 0 | 16 / 24 | +12.0 |
| trumpet | Ventil | auf | kern | 15 | 0 | -0.2 / -0.8 | 0 | 9 / 12 | +27.1 |
| trumpet | beides | ab | E | 3 | 0 | -0.5 / -2.6 | 0 | 27 / 27 | +10.7 |
| trumpet | beides | ab | Eb10 | 3 | 0 | -0.5 / -3.1 | 0 | 25 / 27 | +9.6 |
| trumpet | beides | ab | Eb20 | 3 | 0 | -0.5 / -1.9 | 0 | 27 / 29 | +9.4 |
| trumpet | beides | ab | Ew5 | 3 | 0 | -10.7 / -19.6 | 0 | 29 / 31 | +1.9 |
| trumpet | beides | ab | Ew3 | 3 | 0 | -3.0 / -12.6 | 0 | 25 / 27 | +5.6 |
| trumpet | beides | ab | kern | 3 | 0 | -0.5 / -0.9 | 0 | 13 / 13 | +22.6 |
| trumpet | beides | auf | E | 3 | 0 | -3.8 / -7.4 | 0 | 17 / 19 | +13.0 |
| trumpet | beides | auf | Eb10 | 3 | 0 | -3.8 / -7.4 | 0 | 17 / 19 | +13.0 |
| trumpet | beides | auf | Eb20 | 3 | 0 | -3.8 / -7.4 | 0 | 17 / 19 | +13.0 |
| trumpet | beides | auf | Ew5 | 3 | 0 | -14.7 / -23.2 | 1 | 27 / 31 | +2.8 |
| trumpet | beides | auf | Ew3 | 3 | 0 | -9.2 / -13.4 | 0 | 15 / 21 | +5.2 |
| trumpet | beides | auf | kern | 3 | 0 | -0.8 / -6.5 | 0 | 11 / 15 | +11.3 |
| alphorn | 2. Naturton | ab | E | 3 | 0 | -17.8 / -18.7 | 0 | 894 / 1162 | -3.0 |
| alphorn | 2. Naturton | ab | Eb10 | 3 | 0 | -17.1 / -18.0 | 0 | 828 / 1074 | -2.4 |
| alphorn | 2. Naturton | ab | Eb20 | 3 | 0 | -18.0 / -18.9 | 0 | 920 / 1210 | -3.0 |
| alphorn | 2. Naturton | ab | Ew5 | 3 | 0 | -22.0 / -23.4 | 2 | 1106 / 1524 | -5.7 |
| alphorn | 2. Naturton | ab | Ew3 | 3 | 0 | -21.3 / -21.5 | 1 | 1010 / 1332 | -4.5 |
| alphorn | 2. Naturton | ab | kern | 3 | 0 | -18.4 / -19.6 | 0 | 980 / 1632 | -2.1 |
| alphorn | 2. Naturton | auf | E | 3 | 0 | -0.0 / -0.1 | 0 | 160 / 186 | +4.1 |
| alphorn | 2. Naturton | auf | Eb10 | 3 | 0 | -0.0 / -0.1 | 0 | 160 / 186 | +4.1 |
| alphorn | 2. Naturton | auf | Eb20 | 3 | 0 | -0.0 / -0.1 | 0 | 160 / 186 | +4.1 |
| alphorn | 2. Naturton | auf | Ew5 | 3 | 0 | -0.0 / -2.5 | 0 | 152 / 182 | +4.8 |
| alphorn | 2. Naturton | auf | Ew3 | 3 | 0 | -0.1 / -1.5 | 0 | 158 / 182 | +4.0 |
| alphorn | 2. Naturton | auf | kern | 3 | 0 | -0.1 / -0.1 | 0 | 158 / 182 | +4.3 |
| alphorn | Nachbar | ab | E | 33 | 0 | -1.2 / -4.7 | 0 | 14 / 56 | +3.4 |
| alphorn | Nachbar | ab | Eb10 | 33 | 0 | -1.3 / -4.8 | 0 | 20 / 62 | +2.5 |
| alphorn | Nachbar | ab | Eb20 | 33 | 0 | -1.5 / -5.6 | 0 | 26 / 60 | +2.3 |
| alphorn | Nachbar | ab | Ew5 | 33 | 0 | -8.3 / -19.0 | 0 | 24 / 68 | +2.0 |
| alphorn | Nachbar | ab | Ew3 | 33 | 0 | -4.1 / -15.4 | 0 | 17 / 68 | +2.4 |
| alphorn | Nachbar | ab | kern | 33 | 0 | -1.0 / -3.3 | 0 | 14 / 56 | +2.4 |
| alphorn | Nachbar | auf | E | 33 | 0 | -2.5 / -6.2 | 0 | 22 / 74 | +3.6 |
| alphorn | Nachbar | auf | Eb10 | 33 | 0 | -2.5 / -6.2 | 0 | 22 / 74 | +3.6 |
| alphorn | Nachbar | auf | Eb20 | 33 | 0 | -2.5 / -6.2 | 0 | 22 / 74 | +3.6 |
| alphorn | Nachbar | auf | Ew5 | 33 | 0 | -11.6 / -21.4 | 0 | 28 / 74 | +2.9 |
| alphorn | Nachbar | auf | Ew3 | 33 | 0 | -7.6 / -14.1 | 0 | 23 / 60 | +3.6 |
| alphorn | Nachbar | auf | kern | 33 | 0 | -3.3 / -9.6 | 0 | 25 / 74 | +3.8 |
| alphorn | Sprung | ab | E | 9 | 0 | -1.1 / -3.5 | 0 | 12 / 16 | +5.9 |
| alphorn | Sprung | ab | Eb10 | 9 | 0 | -1.7 / -8.4 | 0 | 32 / 60 | +0.7 |
| alphorn | Sprung | ab | Eb20 | 9 | 0 | -2.3 / -15.1 | 0 | 48 / 98 | +0.4 |
| alphorn | Sprung | ab | Ew5 | 9 | 0 | -9.8 / -16.7 | 0 | 16 / 24 | +1.8 |
| alphorn | Sprung | ab | Ew3 | 9 | 0 | -4.6 / -9.8 | 0 | 12 / 24 | +3.7 |
| alphorn | Sprung | ab | kern | 9 | 0 | -1.6 / -3.1 | 0 | 12 / 42 | +1.9 |
| alphorn | Sprung | auf | E | 12 | 0 | -0.9 / -4.7 | 0 | 32 / 80 | +3.7 |
| alphorn | Sprung | auf | Eb10 | 12 | 0 | -0.9 / -4.7 | 0 | 32 / 80 | +3.7 |
| alphorn | Sprung | auf | Eb20 | 12 | 0 | -0.9 / -4.7 | 0 | 32 / 80 | +3.7 |
| alphorn | Sprung | auf | Ew5 | 12 | 0 | -6.5 / -26.1 | 0 | 38 / 84 | +2.6 |
| alphorn | Sprung | auf | Ew3 | 12 | 0 | -3.0 / -10.5 | 0 | 29 / 64 | +3.1 |
| alphorn | Sprung | auf | kern | 12 | 0 | -2.0 / -7.1 | 0 | 36 / 100 | +6.1 |
