# Arban, *Fantaisie brillante* — Lautheit über der Zeit und Mischung Trompete gegen Klavier (S277)

Vorbild: der Guilmant in S276 (`2026-12-15_S276_guilmant_lautheit.md`, Entscheid GL1 a: beide Tafeln ×0,5, Posaune
+14 dB im Kanal). Der Loop `modelled_instruments/full/arban_fantaisie_brillante_demo.lvloop` stand nach S276 auf
Platzhaltern (`ARBAN_DYNAMIK` 0,5, `ARBAN_TROMPETE_DB` 0, `ARBAN_LAUTSTAERKE` 0,5).

## Vorgehen

`2026-12-15_S277_arban_varianten.py` schreibt den Loop je Faktor auf die Tafeln (Trompete je Taste, Klavier, Akzent des
Klaviers mit) zweimal — nur Trompete, nur Klavier —, Kanal 0 dB, Lautstärke des Loops 0,125. Gerechnet über „Loop Werte:
ein Loop als WAV“ (`LUMIVIZ_LOOP_WAV`, Release-clang; sechs Fassungen in 17 s). Gemessen mit
`2026-12-15_S277_arban_mischen.py` (Short-term 3 s im Schritt 1 s, K-Bewertung; Trompete − Klavier nur in Fenstern, in
denen die Trompete spielt; LRA nach EBU Tech 3342; Zeit → gespielter Takt über die Tempo-Spur, → notierter über `FORM`).

**Lautstärke 0,125 statt 0,5:** bei 0,5 erreicht das Klavier allein 0,0 dBFS, der Limiter greift schon beim Rechnen.
Gegenprobe: bei 0,5 und bei 0,125 dieselben Abstände auf 0,2 dB — der Limiter fasste nur kurze Spitzen.

## Kanäle allein (Tafeln ×0,5)

| | Median | 10 % | 95 % | höchste | LRA |
|---|---|---|---|---|---|
| Trompete | −43,9 | −46,3 | −36,9 | −33,3 (T. 33–37) | 9,4 LU |
| Klavier | −35,8 | −39,8 | −26,3 | −25,2 (T. 1–4) | 13,4 LU |

(LUFS, Short-term, bei Lautstärke 0,125.) Die Trompete liegt ab dem Thema mit Variationen (ab T. 56, rund 140 s) fast
gleichbleibend bei −43 / −44; am lautesten die hohe Lage in T. 33–37. Das Klavier ist im Vorspiel (T. 1–4), in T. 54 und
im Schluss (T. 159–160) am lautesten, unter den Variationen bei −36 … −40.

## Mischung

Trompete − Klavier (Median / 10 % / 90 %), LRA des Gemischs, leise Fenster (10 %, LUFS bei 0,125):

| Tafeln | Trompete | Trompete − Klavier | LRA | leise Fenster |
|---|---|---|---|---|
| ×0,5 | +0 dB | −7,7 / −16,4 / −3,4 | 12,3 LU | −38,5 |
| ×0,5 | +6 dB | −1,7 / −10,4 / +2,6 | 10,5 LU | −36,3 |
| ×0,5 | +9 dB | +1,3 / −7,4 / +5,6 | 9,9 LU | −35,3 |
| ×0,5 | +12 dB | +4,3 / −4,4 / +8,6 | 10,5 LU | −34,8 |
| ×0,5 | +14 dB | +6,3 / −2,4 / +10,6 | 11,6 LU | −34,4 |
| ×0,5 | +16 dB | +8,3 / −0,4 / +12,6 | 13,2 LU | −34,3 |
| ×0,7 | +12 dB | +3,1 / −8,7 / +7,8 | 13,4 LU | −38,3 |
| ×0,7 | +14 dB | +5,1 / −6,7 / +9,8 | 14,6 LU | −38,1 |
| ×1,0 | +0 dB | −9,2 / −25,7 / −4,7 | 20,1 LU | −46,3 |
| ×1,0 | +12 dB | +2,8 / −13,7 / +7,3 | 18,2 LU | −43,5 |
| ×1,0 | +14 dB | +4,8 / −11,7 / +9,3 | 19,2 LU | −43,5 |

Zum Vergleich der Guilmant nach GL1 a (×0,5, Posaune +14 dB): +3,8 / −3,5 / +11,0, LRA 14,9 LU.

Wie am Guilmant richtet die Verstärkung der Trompete die Balance, die Spanne folgt den Tafeln; mit vollen Tafeln liegt
die LRA wieder bei 18–20 LU (der Befund „mal fast nichts, mal fast zu laut“ aus S276).

**Entscheid AR4 a (Patrik S277):** beide Tafeln im Arban ×0,5, die Trompete +12 dB im Kanal (`ARBAN_DYNAMIK`,
`ARBAN_TROMPETE_DB`) — die Balance des Guilmant nach GL1 a. Verworfen: b (×0,5, +14 dB wie GL1 a — die Trompete stünde
2,5 dB weiter vorn als die Posaune), c (×0,7, +12 dB — in einem Zehntel der Zeit 8,7 dB unter dem Klavier).

**Lautstärke (LV1 a):** mit AR4 a bei 0,5 Spitze +6,472 dBFS über zwei Durchläufe → `ARBAN_LAUTSTAERKE` 0,2067,
nachgemessen −1,200 dBFS.
