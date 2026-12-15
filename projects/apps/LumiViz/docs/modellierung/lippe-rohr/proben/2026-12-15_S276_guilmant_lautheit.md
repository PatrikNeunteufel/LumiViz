# Guilmant op. 88 — Lautheit über der Zeit, Balance und Spanne (S276, GL1 a)

Befund Patrik beim ersten Hören (S276): „die Lautstärke war extrem unterschiedlich, mal hört man (von beidem) fast gar
nichts, mal wird es dann fast zu laut“. Gemessen am gerechneten Loop.

## Vorgehen

Der Loop `modelled_instruments/full/guilmant_morceau_op88_demo.lvloop` (Stand vor GL1 a: beide Tafeln voll, beide
Kanäle 0 dB) in drei Fassungen — gesamt, nur Posaune, nur Klavier (der andere Kanal aus) — über den Test „Loop Werte: ein
Loop als WAV“ (`LUMIVIZ_LOOP_WAV`) gerechnet. Varianten mit gestauchten Tafeln schreibt
`2026-12-15_S276_guilmant_varianten.py` (Faktor auf alle dB-Werte der Posaune je Taste und des Klaviers, der Akzent des
Klaviers mit). Gemessen mit `2026-12-15_S276_guilmant_lautheit_zeit.py` (Short-term 3 s im Schritt 1 s, K-Bewertung,
Zeit → Takt über die Tempo-Spur) und `2026-12-15_S276_guilmant_mischen.py` (Kanäle linear gemischt mit Verstärkung,
Abstand Posaune − Klavier in den Fenstern, in denen die Posaune spielt; LRA nach EBU Tech 3342).

## Ergebnis vor GL1 a

| | Median | 10 % | 95 % | höchste | niedrigste | LRA |
|---|---|---|---|---|---|---|
| gesamt | −28,8 | −37,9 | −15,6 | −11,1 (T. 115) | −50,0 (T. 36) | 21,7 LU |
| Klavier | −28,6 | −38,3 | −15,7 | −11,2 | −51,4 | 21,7 LU |
| Posaune | −40,6 | −49,8 | −26,2 | −21,7 | −66,6 | 22,2 LU |

(LUFS, Short-term.) Wo die Posaune spielt, liegt sie im Median 10,9 dB unter dem Klavier (10 %: −19,0, 90 %: −3,4).

## Varianten

| Tafeln | Posaune | Posaune − Klavier (Median / 10 % / 90 %) | LRA | leise Fenster (10 %) |
|---|---|---|---|---|
| ×1,0 | +0 dB | −10,9 / −19,0 / −3,4 | 21,8 LU | −37,8 LUFS |
| ×1,0 | +14 dB | +3,1 / −5,0 / +10,6 | 22,8 LU | −34,0 |
| ×0,7 | +14 dB | +3,5 / −4,0 / +11,0 | 18,3 LU | −28,9 |
| ×0,5 | +14 dB | +3,8 / −3,5 / +11,0 | 14,9 LU | −25,4 |

Die Verstärkung der Posaune richtet die Balance, nicht die Spanne; die Spanne folgt den Tafeln, ein Rest von rund
12–15 LU kommt aus der Partitur, dem Register und der Dichte der Akkorde.

**Entscheid GL1 a (Patrik S276):** beide Tafeln im Guilmant ×0,5, die Posaune +14 dB im Kanal; die Tafeln bleiben als
Messwerte stehen (`STUFEN_POSAUNE`, `NOCTURNE_STUFEN`), der Faktor gilt im Stück (`GUILMANT_DYNAMIK`).

## Nebenbefund: Abspielmarke

Ende des Signals 396,2 s, Loop 398,3 s (2,4 s Rest nach der letzten Note) — der Ton war richtig. Die Marke im Loop-Panel
rechnete ohne Tempo-Spur (`Spieler::stelleSchritte` teilte durch einen festen Schritt, fest bei ♩ = 63 wären es 518 s)
und sprang bei drei Vierteln der Spuren zum Anfang. Behoben in `src/loop/Spieler.cpp` (Stelle, Springen, Start über die
Zeitachse), Test „Loop Spieler S276: die Stelle in Schritten folgt der Tempo-Spur“.
