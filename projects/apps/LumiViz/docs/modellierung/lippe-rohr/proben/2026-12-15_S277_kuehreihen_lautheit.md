# Kühreihen der Appenzeller — Mischung Alphorn, Gitarre, Klavier (S277)

Vorbild: Guilmant (GL1 a) und Arban (AR4 a, `2026-12-15_S277_arban_lautheit.md`). Der Loop
`modelled_instruments/full/kuehreihen_appenzeller_demo.lvloop` (♩ = 76 vorläufig, gedruckt ist keine Dynamik: alles mf,
die Tafeln × 0,5; das Alphorn ohne gemessene Tafel mit dem mf der Trompete).

## Vorgehen

`2026-12-15_S277_kuehreihen_varianten.py` schreibt den Loop dreimal, je nur ein Kanal an, alle Kanäle 0 dB, Lautstärke
0,125; gerechnet über „Loop Werte: ein Loop als WAV“ (`LUMIVIZ_LOOP_WAV`, Release-clang, 232 s Ton). Gemessen mit
`2026-12-15_S277_kuehreihen_mischen.py` (Short-term 3 s im Schritt 1 s, K-Bewertung; Alphorn − Begleitung in Fenstern,
in denen das Alphorn spielt; Gitarre − Klavier, wo beide spielen; LRA nach EBU Tech 3342).

Nebenbefund: ein Muster trägt höchstens 64 Takte. Mit zwei Schlägen je Loop-Takt (2/4) brach der Ton nach 128 Vierteln
(101 s) ab; der Loop rechnet deshalb wie Guilmant und Arban mit 16 Schlägen je Takt (`KUEH_SCHLAEGE`).

## Kanäle allein (LUFS, Short-term, bei Lautstärke 0,125)

| | Median | LRA |
|---|---|---|
| Alphorn | −40,4 | 6,2 LU |
| Gitarre | −36,3 | 3,8 LU |
| Klavier | −35,5 | 3,1 LU |

## Mischung

Alphorn − Begleitung und Gitarre − Klavier (Median / 10 % / 90 %), LRA des Gemischs:

| Alphorn | Gitarre | Alphorn − Begleitung | Gitarre − Klavier | LRA |
|---|---|---|---|---|
| +0 dB | 0 dB | −7,8 / −10,3 / −3,7 | −0,8 / −2,3 / +0,2 | 2,6 LU |
| +6 dB | 0 dB | −1,8 / −4,3 / +2,3 | −0,8 | 2,4 LU |
| +9 dB | 0 dB | +1,2 / −1,3 / +5,3 | −0,8 | 3,2 LU |
| +12 dB | 0 dB | +4,2 / +1,7 / +8,3 | −0,8 | 3,7 LU |
| +12 dB | −6 dB | +6,2 / +3,5 / +10,1 | −6,8 / −8,3 / −5,8 | 4,4 LU |
| +12 dB | +6 dB | +0,5 / −1,9 / +4,8 | +5,2 / +3,7 / +6,2 | 3,0 LU |

Zum Vergleich: Guilmant nach GL1 a +3,8 / −3,5 / +11,0; Arban nach AR4 a +4,3 / −4,4 / +8,6.

Die Spanne ist klein (2–4 LU), weil gedruckt keine Dynamik steht; sie kommt aus Lage und Dichte.

**Entscheid KH3 a (Patrik S277):** Alphorn +12 dB, Gitarre und Klavier 0 dB (`KUEH_ALPHORN_DB`, `KUEH_GITARRE_DB`) —
die Balance von GL1 a und AR4 a, beide Begleitungen gleich laut wie gedruckt. Verworfen: b (Gitarre −6 dB, das Klavier
führt — eine Bearbeitung, die der Druck nicht vorgibt). Kippt, wenn beide Begleitungen zusammen zu dicht klingen.

**KH4 a (Patrik S277):** das Tempo wird hier recherchiert (wie AR2 a), bis dahin ♩ = 76.
