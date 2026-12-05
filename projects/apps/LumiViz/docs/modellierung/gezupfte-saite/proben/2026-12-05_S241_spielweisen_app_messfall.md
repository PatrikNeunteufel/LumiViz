# Gezupfte Saite — Spielweisen über den Weg der App (34k-8g-1)

> Geschrieben vom Testfall `Loop 34k-8g-1 Messfall` (`LUMIVIZ_8G_MESSUNG`), nicht von Hand. Gitarre, Laute, Oud als eigene Datei, geladen wie im Programm; je Spielweise ein Loop (ein Takt, 120 BPM, 2 s) durch Planung und Rechenkern, mit Körper und mitschwingenden Saiten. Die Note auf der mittleren Saite am 2. Bund, 1 s; Ketten wechseln nach 250 ms; der Akkord ist der erste Dur-Akkord der mitgelieferten Sammlung. *gegen* = Momentary-Maximum gegen Down (das Flageolett gegen die leere Saite); *Spitze* = Sample-Spitze des Durchlaufs — die Testinstrumente tragen noch keinen gemessenen Pegel (der kommt mit der `.lvinst` in 34k-9), deshalb zählt nur *Spitze gegen Down*; *lautester Ton* = Momentary-Maximum des lautesten Einzeltons mit seiner Note; *Rechenzeit* = Töne des Durchlaufs auf einem Thread, das Kleinere aus zwei Läufen, gegen die Dauer der gerechneten Töne; *davon Kern* = derselbe Auftrag nur am Kern (Aufbau und Schleife über die Länge des Klangs, ohne Faltung mit dem Körper); *Steg s* = derselbe Auftrag durch `rechneStegTon` (Kern, Faltung, Ende am Druck); *Ton s* = `rendereTon` mit schon geladenem Instrument; *Tondauer* = Summe der Längen der gerechneten Klänge.

| Instrument | Spielweise | Töne | LUFS integriert | Momentary max | gegen LU | Spitze dBFS | Spitze gegen Down dB | lautester Ton LUFS (Note) | Rechenzeit s (% der Tondauer) | davon Kern s (%) | Steg s | Ton s | Tondauer s |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| classical_guitar | Down | 1 | -19.3 | -9.5 | — | 3.8 | — | -3.5 (57) | 0.45 (22.3 %) | 0.34 (17.1 %) | 0.44 | 0.43 | 2.00 |
| classical_guitar | Up | 1 | -19.2 | -10.0 | -0.5 | 3.5 | -0.3 | -4.0 (57) | 0.46 (23.0 %) | 0.35 (17.3 %) | 0.44 | 0.45 | 2.00 |
| classical_guitar | Palm mute | 1 | -15.7 | -12.8 | -3.3 | 1.9 | -1.9 | -6.8 (57) | 0.42 (26.2 %) | 0.33 (20.9 %) | 0.42 | 0.42 | 1.60 |
| classical_guitar | Down leer | 1 | -12.1 | -5.3 | 4.3 | 5.3 | 1.5 | 0.8 (55) | 0.49 (24.4 %) | 0.39 (19.4 %) | 0.48 | 0.46 | 2.00 |
| classical_guitar | Harmonic (12. Bund) | 1 | -18.5 | -13.4 | -8.1 (leer) | -2.4 | -6.3 | -7.4 (67) | 0.51 (25.7 %) | 0.38 (18.9 %) | 0.48 | 0.48 | 2.00 |
| classical_guitar | Tapping | 1 | -26.6 | -18.2 | -8.7 | -5.2 | -9.0 | -12.2 (57) | 0.45 (22.5 %) | 0.34 (17.2 %) | 0.47 | 0.45 | 2.00 |
| classical_guitar | Hammer-on 2 → 4 | 3 | -13.7 | -7.7 | 1.9 | 3.8 | 0.0 | -1.6 (57) | 0.57 (19.0 %) | 0.45 (14.8 %) | 0.54 | 0.55 | 3.00 |
| classical_guitar | Pull-off 4 → 2 | 3 | -12.8 | -6.6 | 2.9 | 3.9 | 0.1 | -0.6 (59) | 0.59 (19.6 %) | 0.46 (15.3 %) | 0.54 | 0.55 | 3.00 |
| classical_guitar | Slide 2 → 4 | 3 | -14.0 | -8.2 | 1.3 | 3.8 | 0.0 | -2.2 (57) | 0.49 (16.5 %) | 0.37 (12.3 %) | 0.48 | 0.47 | 3.00 |
| classical_guitar | Bend 1 Halbton | 1 | -12.8 | -6.9 | 2.6 | 3.9 | 0.0 | -0.9 (57) | 0.47 (23.5 %) | 0.38 (18.9 %) | 0.46 | 0.47 | 2.00 |
| classical_guitar | Vibrato 30 Cent | 1 | -15.6 | -8.4 | 1.1 | 3.9 | 0.0 | -2.4 (57) | 0.50 (25.1 %) | 0.36 (18.2 %) | 0.47 | 0.47 | 2.00 |
| classical_guitar | Strum Down A | 5 | -8.3 | -2.1 | 7.4 | 6.6 | 2.7 | -0.8 (61) | 2.26 (22.6 %) | 1.75 (17.5 %) | 2.29 | 2.27 | 10.00 |
| classical_guitar | Strum Up A | 5 | -8.0 | -1.5 | 8.0 | 10.2 | 6.4 | -0.5 (61) | 2.26 (22.6 %) | 1.69 (16.9 %) | 2.19 | 2.18 | 10.00 |
| classical_guitar | Strum Down, Capo 2 | 5 | -7.9 | -1.0 | 8.5 | 11.9 | 8.0 | -0.7 (54) | 2.21 (22.1 %) | 1.71 (17.1 %) | 2.21 | 2.22 | 10.00 |
| lute | Down | 1 | -28.2 | -23.3 | — | -11.9 | — | -17.3 (55) | 0.63 (31.4 %) | 0.49 (24.6 %) | 0.61 | 0.61 | 2.00 |
| lute | Up | 1 | -28.4 | -23.3 | -0.0 | -11.9 | 0.0 | -17.3 (55) | 0.63 (31.5 %) | 0.49 (24.4 %) | 0.63 | 0.62 | 2.00 |
| lute | Palm mute | 1 | -32.1 | -29.5 | -6.3 | -13.8 | -2.0 | -23.5 (55) | 0.60 (37.3 %) | 0.48 (29.9 %) | 0.59 | 0.60 | 1.60 |
| lute | Down leer | 1 | -26.7 | -19.1 | 4.1 | -6.8 | 5.1 | -13.1 (53) | 0.62 (31.2 %) | 0.49 (24.4 %) | 0.62 | 0.63 | 2.00 |
| lute | Harmonic (12. Bund) | 1 | -27.7 | -20.1 | -0.9 (leer) | -8.0 | 3.9 | -14.1 (65) | 0.65 (32.3 %) | 0.52 (25.9 %) | 0.65 | 0.66 | 2.00 |
| lute | Tapping | 1 | -36.2 | -29.9 | -6.6 | -16.5 | -4.7 | -23.9 (55) | 0.61 (30.3 %) | 0.48 (23.8 %) | 0.60 | 0.61 | 2.00 |
| lute | Hammer-on 2 → 4 | 3 | -23.5 | -20.4 | 2.9 | -11.2 | 0.7 | -14.3 (55) | 0.76 (25.4 %) | 0.65 (21.7 %) | 0.78 | 0.76 | 3.00 |
| lute | Pull-off 4 → 2 | 3 | -25.2 | -18.4 | 4.9 | -7.3 | 4.6 | -12.4 (57) | 0.77 (25.7 %) | 0.64 (21.2 %) | 0.79 | 0.78 | 3.00 |
| lute | Slide 2 → 4 | 3 | -27.0 | -22.6 | 0.7 | -11.9 | 0.0 | -16.5 (55) | 0.64 (21.4 %) | 0.51 (16.9 %) | 0.64 | 0.64 | 3.00 |
| lute | Bend 1 Halbton | 1 | -24.3 | -20.5 | 2.8 | -11.8 | 0.0 | -14.5 (55) | 0.65 (32.6 %) | 0.51 (25.5 %) | 0.65 | 0.66 | 2.00 |
| lute | Vibrato 30 Cent | 1 | -28.3 | -23.0 | 0.3 | -11.8 | 0.1 | -16.9 (55) | 0.69 (34.5 %) | 0.52 (26.0 %) | 0.66 | 0.65 | 2.00 |
| lute | Strum Down A | 4 | -14.9 | -9.7 | 13.6 | -1.5 | 10.3 | -6.1 (49) | 2.51 (31.3 %) | 1.98 (24.8 %) | 2.47 | 2.52 | 8.00 |
| lute | Strum Up A | 4 | -15.1 | -9.8 | 13.4 | 0.2 | 12.1 | -6.2 (49) | 2.69 (33.6 %) | 1.97 (24.6 %) | 2.44 | 2.45 | 8.00 |
| lute | Strum Down, Capo 2 | 4 | -13.4 | -7.1 | 16.1 | 2.2 | 14.1 | -5.4 (59) | 2.54 (31.8 %) | 1.97 (24.6 %) | 2.44 | 2.53 | 8.00 |
| oud | Down | 1 | -18.8 | -15.0 | — | -7.5 | — | -8.9 (52) | 0.63 (31.5 %) | 0.50 (24.8 %) | 0.61 | 0.63 | 2.00 |
| oud | Up | 1 | -19.0 | -15.0 | -0.0 | -7.5 | 0.0 | -9.0 (52) | 0.63 (31.5 %) | 0.50 (25.1 %) | 0.62 | 0.63 | 2.00 |
| oud | Palm mute | 1 | -25.2 | -21.3 | -6.3 | -9.1 | -1.6 | -15.3 (52) | 0.58 (36.0 %) | 0.47 (29.3 %) | 0.57 | 0.57 | 1.60 |
| oud | Down leer | 1 | -17.9 | -12.7 | 2.3 | -6.2 | 1.4 | -6.7 (50) | 0.61 (30.7 %) | 0.49 (24.7 %) | 0.61 | 0.61 | 2.00 |
| oud | Harmonic (12. Bund) | 1 | -32.5 | -25.6 | -12.9 (leer) | -14.5 | -6.9 | -19.6 (62) | 0.64 (32.2 %) | 0.53 (26.4 %) | 0.64 | 0.65 | 2.00 |
| oud | Tapping | 1 | -24.3 | -20.0 | -5.1 | -11.5 | -4.0 | -14.0 (52) | 0.62 (30.8 %) | 0.48 (24.1 %) | 0.60 | 0.60 | 2.00 |
| oud | Hammer-on 2 → 4 | 3 | -15.4 | -13.2 | 1.8 | -6.9 | 0.6 | -7.2 (52) | 0.79 (26.3 %) | 0.65 (21.7 %) | 0.78 | 0.78 | 3.00 |
| oud | Pull-off 4 → 2 | 3 | -16.1 | -11.9 | 3.1 | -4.8 | 2.7 | -5.9 (54) | 0.78 (26.0 %) | 0.65 (21.8 %) | 0.79 | 0.79 | 3.00 |
| oud | Slide 2 → 4 | 3 | -17.9 | -14.6 | 0.4 | -7.5 | 0.0 | -8.6 (52) | 0.67 (22.2 %) | 0.51 (17.1 %) | 0.64 | 0.64 | 3.00 |
| oud | Bend 1 Halbton | 1 | -17.1 | -14.0 | 1.0 | -7.5 | 0.1 | -8.0 (52) | 0.65 (32.4 %) | 0.52 (26.2 %) | 0.64 | 0.67 | 2.00 |
| oud | Vibrato 30 Cent | 1 | -18.8 | -14.8 | 0.1 | -7.4 | 0.1 | -8.8 (52) | 0.66 (32.8 %) | 0.52 (26.2 %) | 0.65 | 0.65 | 2.00 |
| oud | Strum Down A | 4 | -16.3 | -10.2 | 4.8 | 0.1 | 7.6 | -6.1 (57) | 2.49 (31.1 %) | 2.00 (25.0 %) | 2.48 | 2.49 | 8.00 |
| oud | Strum Up A | 4 | -15.4 | -8.7 | 6.3 | 2.3 | 9.8 | -6.2 (57) | 2.48 (31.1 %) | 1.99 (24.9 %) | 2.50 | 2.50 | 8.00 |
| oud | Strum Down, Capo 2 | 4 | -12.8 | -8.5 | 6.4 | 0.2 | 7.8 | -5.7 (54) | 2.55 (31.8 %) | 1.99 (24.9 %) | 2.49 | 2.49 | 8.00 |
