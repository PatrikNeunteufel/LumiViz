# K1 — die Lippe schwingt im ff nicht periodisch (S275)

> **Session:** LumiViz_Session275_2026-12-14 (Opus 5.5)  
> **Anlass:** Patrik an der Hörliste `blech_34m`: „Trompete hoch klingt synthetisch, zu sauber im Dauerton, am Schluss
> werden drei Töne gleichzeitig gespielt … fast wie Piano“  
> **Proben:** `2026-12-14_S275_blech_periodisch.cpp` / `.txt`, `…_blech_ff_feld.cpp` / `.txt`, `…_blech_ff_grenze.cpp` / `.txt`
> (gebaut mit `2026-12-14_S274_alphorn_bau.bat` gegen die Bibliotheken von S274; Kern unverändert seit S274)

## 1. An der Hörliste

`trumpet_80_a0` (ff): neben jedem Teilton zwei Nebentöne im Abstand ±66 Hz, 18–20 dB unter dem Teilton; 8,4 dB der Energie
liegen neben den Teiltönen, ab 0,3 s gleichbleibend. `trumpet_80_a-9` / `a-18`: −59 / −60 dB. Der Ausklang ist kurz
(50 ms nach dem Ende −33 … −46 dB) und teilt sich dabei in Nachbarfrequenzen (751 / 855 Hz neben 830 Hz).

„Zu sauber“: in jedem Klang der Liste streut die Tonhöhe im Dauerton um 0,00 Cent und der Pegel um weniger als 0,06 dB;
neben den Teiltönen liegt sonst unter −40 dB (Fenster 0,45 s).

## 2. Über alle Tasten (Weg der App, 3 s, letzte Sekunde)

Energie neben den Teiltönen über −30 dB oder stumm:

| | pp | mf | ff |
|---|---|---|---|
| Trompete (29 Tasten) | 0 | 2 (78, 79) | 25 |
| Posaune (35) | 0 | 2 (73, 74) | 23 |
| Alphorn (20) | 0 | 1 (66, −29 dB) | 0 |

## 3. Ursache

Der Stimmer prüft „steht“ (`BlechMessung.cpp:183-184`) und „hält“ beim Ende der Kennlinie (`BlechStimmen.cpp:477-496`)
nur am Hub des Kessels, an ±60 Cent und am Pegel. Ob der Ton periodisch ist, prüft er nicht. Ein quasiperiodischer Ton mit
gleichbleibenden Nebentönen besteht beides; das Ende der Kennlinie liegt deshalb über dem ff (3,4 · Schwelle, LR14 a).

Feld Lippe 0,90 … 1,10 der gestimmten gegen `ffFaktor` 3,4 … 1,8 (Trompete 60, 68, 74, 80; Posaune 41, 62, 72): bei 3,4
hat **keine** der sieben Tasten eine periodische Stelle (≤ −40 dB) innerhalb ±10 Cent; periodisch wird es erst um
1,8–3,0 · Schwelle, an der gestimmten Lippe. Es liegt am Blasdruck, nicht an der Lippe.

## 4. Was eine Grenze am periodischen Druck kostet

Je Taste der größte Faktor, bis zu dem der Ton periodisch und ±10 Cent bleibt (ff-Lippe wie gestimmt), Mediane:

| | Grenze | ff − pp heute → an der Grenze | Schwerpunkt ff heute → an der Grenze (· f0) | ohne periodische Stelle ab 1,8 |
|---|---|---|---|---|
| Trompete | 2,2 | 10,2 → 5,7 dB (Taste 66: 3,5) | 5,86 → 4,22 | 59, 78 |
| Posaune | 3,0 | 13,6 → 11,9 dB (Taste 41: 6,6) | 4,99 → 4,50 | 73, 74 |
| Alphorn | 3,4 | 9,7 → 9,7 dB | 1,08 → 1,08 | 64, 66 |

Eine Grenze macht den ff der Trompete sauber, nimmt ihm aber die Hälfte des Abstands zum pp und einen guten Teil der
Helligkeit. Die Blasdrücke nach LR14 a (bis 3,4 · Schwelle) stammen von gespielten Instrumenten, die dort periodisch
klingen: das Modell verlässt die Periodizität früher als das Instrument.

Nebenbei: das Alphorn hat über 61 einen Schwerpunkt von 1,0–1,1 · f0 auch im ff (fast nur der Grundton).
