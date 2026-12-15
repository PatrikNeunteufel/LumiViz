# Tenorposaune pp gegen ff je Ton — TU-Datenbank (S276, Dynamiktafel des Blechs, 34m-10b)

Zweck: Vorlage für die Dynamiktafel der Posaune im Guilmant (*Morceau symphonique* op. 88). Am Blech ist die
Anschlagstufe ein Pegel in dB am Dauerton (BD1 a, BD2 a; unter der Dynamik der Taste der Rest als Pegel, BD3 a): eine
Note bei −x dB klingt x dB leiser als ff an derselben Taste. Gesucht ist daher, wie weit eine echte Posaune je Ton von ff
nach pp reicht.

## Quellen

- Weinzierl u. a. 2018, „Sound power and timbre as cues for the dynamic strength of orchestral instruments“, JASA 144
  (3), Tab. I, S. 1352 (am Seitenbild gelesen; die Textebene vertauscht die Zeilen): Tenorposaune modern (B/F)
  L_W,ff,max 113, L_W,pp,min 68, L_W,ff,av 112, L_W,pp,av 82 dB — mittlerer Abstand **30 dB** (gewichtet nach der
  Tonverteilung in Beethovens Sinfonien). pp = „so leise wie möglich“, ff = „so laut wie möglich“ (Tab. I, Kopf).
- Die zugehörigen Aufnahmen: TU Berlin, DepositOnce 19858 v3, `2_Tenor_trombone_modern_recordings.zip` (46 Töne G1–F5 je
  pp und ff, 32 Mikrofone, reflexionsarm), unter `…\cmake\samples\Klasse 7 - Lippe-Rohr\TU_Berlin_Weinzierl_DepositOnce19858\`
  (CC BY-NC-SA 4.0, nicht im Repo).

## Messung

`2026-12-15_S276_tu_posaune_pegel.m` (Octave 11, nach `gezupfte-saite/proben/2026-11-17_S203_kq33_tu_lautheit.m`): je
SOFA-Datei der Ton aus dem einseitigen Spektrum, auf 48 kHz, K-Bewertung nach BS.1770, Leistung gemittelt über die 32
Mikrofone, Momentary 0,4 s im Schritt 0,1 s; `L_max` der höchste Wert, `L_dauer` der Median der Werte bis 10 dB unter
dem höchsten (der gehaltene Teil, nah am Maß des Stimmers `dauertonPegel`). Ergebnis
`2026-12-15_S276_tu_posaune_pegel.tsv`, Auswertung `2026-12-15_S276_tu_posaune_auswerten.py`.

## Ergebnis (ff − pp am gehaltenen Teil)

| Tasten | ff − pp |
|---|---|
| 31–65 (G1–F4) | 30,8 … 37,4 dB |
| 66–70 (F♯4–B♭4) | 23,7 … 27,7 dB |
| 71–77 (B4–F5) | 12,3 … 21,9 dB |

Median über alle 44 Töne mit beiden Stärken 32,7 dB (12,3 … 37,4). Die Töne des Guilmant (Tasten 34–73, 31 Tasten, alle
gemessen), nach Dauer gewichtet: **32,0 dB**. `L_max` statt `L_dauer` gibt je Ton 0–3,5 dB weniger. Gegen Weinzierl
Tab. I (30 dB, Schallleistung) passt das auf 2 dB.

Das Modell der Posaune reicht über die Stärke ff − pp am Dauerton 6,2 … 14,6 … 18,5 dB
(`2026-12-14_S272_stufe_staerke.md`); den Rest bis zur Stufe trägt der Pegel (BD3 a) mit dem Klang des pp der Taste.

## Offen

pp und ff sind die Grenzen des Spielbaren, keine gespielten Stufen. Für p, mf, f gibt die TU-Datenbank nichts. Die
Iowa-Aufnahme 1997 (pp, mf, ff, E2–C5, reflexionsarm, eine Niere in 5 ft) hätte mf je Ton.
