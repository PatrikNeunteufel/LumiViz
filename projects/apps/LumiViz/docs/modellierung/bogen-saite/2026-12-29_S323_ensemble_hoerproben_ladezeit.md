# Ensemble: Ladezeit und vier gegen acht Stimmen (36-9e)

> **Stand:** 2026-12-29 (Session 323, Opus 5.6)  
> **Zweck:** Kipppunkte von BO36 a bis BO39 a prüfen: lädt ein ganzes Stück zu lange, und sind vier Stimmen von acht zu unterscheiden?  
> **Ergebnis:** Die Ladezeit kippt BO36 a nicht. Am Signal sind vier und acht Stimmen verschieden, der Unterschied ist klein. Ob man ihn hört, ist offen: Die
> Hörliste `ensemble_36` ist geschrieben und noch nicht gehört.

## 1 Ladezeit

Probestück aus `test_LoopBowSection.cpp` (`LUMIVIZ_36_9E_PIECE`): 32 Takte bei ♩ = 126, vier Stimmen (Violine 1 und 2, Viola, Cello), 704 Töne, durchgehend Vibrato, Begleitung in
Achteln. Ein Durchlauf dauert mit einem Takt Pause am Anfang 62,9 s. Es ist für die Messung geschrieben und zitiert nichts. Kein Ton kommt zweimal vor, weil jeder seine eigene Saat hat;
Wiederholungen sparen also nichts.

Gemessen mit `test_LoopStart` auf 15 Threads wie im Programm, 48 kHz, Release-clang, zwei Läufe:

| Stimmen je Gruppe | Rechenarbeit (s) | alles fertig nach (s) | Start nach (s) | danach angehalten |
|---|---|---|---|---|
| 1 | 54 / 60 | 3,3 / 3,5 | 0,1 / 0,1 | nie |
| 4 | 96 / 103 | 7,2 / 7,2 | 0,8 / 0,3 | nie |
| 8 | 159 / 175 | 12,7 / 13,2 | 0,4 / 0,3 | nie |

- **Man wartet unter 1 s.** Das Loop-Panel beginnt, sobald jeder Ton vor seinem Einsatz fertig wird (LS2 a), und musste danach nie anhalten.
- **Acht Stimmen kosten knapp das Doppelte von vieren**, alles in allem 13 statt 7 s für eine Minute Musik.
- **Auf 8 Threads** wären es aus den gemessenen Zeiten verteilt 21 bis 23 s, also weiter schneller als das Stück.
- Die Schätzung aus S322 (rund 20 s je Minute, mit Kontrabass) liegt in derselben Größe.

**Mit Kontrabass, abgeschätzt, nicht gemessen:** Ein Ton des Kontrabasses kostet unter Last höchstens das 1,8-Fache eines Cellotons (S322). Selbst wenn das Cello hier die ganze Arbeit
machte, kämen höchstens 21 s dazu, zusammen 34 s für 63 s Musik.

Nicht gemessen: Tremolo, Pizzicato, gebundene Noten und Akkorde im Ensemble, dichtere Stücke, andere Rechner.

## 2 Vier gegen acht am Signal

Probe `proben/2026-12-29_S323_ensemble_schweben.py` an den Einzeltönen der Hörliste. **Schweben** ist die Varianz der Intensität eines Teiltons durch das Quadrat ihres Mittels.
Für N gleich starke Stimmen mit unabhängiger Phase ist sie 1 − 1/N: 0,75 bei vier, 0,875 bei acht, 1 bei sehr vielen.

| | Schweben, Median (25 bis 75 %) | Breite bei −10 dB (Cent) | Anstieg 10 bis 90 % (ms) |
|---|---|---|---|
| vier Stimmen | 0,81 (0,73 bis 0,92) | 79 | 190 |
| acht Stimmen | 0,94 (0,88 bis 1,08) | 78 | 169 |
| acht Violinen, ein Körper | 0,98 (0,90 bis 1,06) | 75 | 194 |
| Aufnahmen VSCO 2 CE | 1,04 (0,77 bis 1,29) | 26 | 552 |

- **Der Unterschied hat an allen neun Tönen dasselbe Vorzeichen** und folgt der Rechnung. Er ist klein: Ab vier Stimmen schwebt der Ton schon fast so stark, wie er es überhaupt kann.
- **Die Zahl der Körper** ändert Schweben und Breite nicht erkennbar. Ob drei Violinkörper anders klingen als einer, zeigt diese Messung nicht.
- **Die Aufnahmen spielen anders als unser Ensemble:** Sie setzen rund dreimal so langsam ein und tragen trotz ihres Namens (*susVib*) kaum Vibrato; die Teiltöne sind 26 statt 78 Cent breit.
  Bei ersten Violinen mit Vibrato maß Mattheij 2010 dagegen 82 bis 149 Cent ([Recherche](recherche/2026-12-29_S322_streuung_streichergruppe.md)). Ein Vergleich mit VSCO
  prüft deshalb eher Ansatz und Vibrato als die Zahl der Stimmen.

Reichweite: je Ton ein Zufallslauf von 2,4 s. Tiefe Töne schweben darin nur etwa einmal (Cello D2: 1,43 und 1,57), diese Werte tragen wenig.

## 3 Hörliste `ensemble_36`

`…\cmake\hoerproben\LumiViz\ensemble_36`, gespiegelt im Archiv: 34 Klänge, 30 Punkte (23 Paare, 7 Einzelklänge), −23 LUFS, mit `Hoertest.exe --liste-pruefen` ohne Fehler.
Geschrieben in 44 s.

| Frage | Punkte | Was gegen den Entscheid spräche |
|---|---|---|
| BO36 a: welches ist die größere Gruppe, vier oder acht (Phrase, neun Töne) | 10 | Treffer nur nach Zufall: dann vier Stimmen |
| dazu vier gegen eine Stimme | 1 | — (Kontrolle: das muss man hören) |
| BO37 a: Streuung der Stimmung 10 gegen 6 und 14 Cent | 2 | 6 gewinnt: a klingt verstimmt; 14 gewinnt: a klingt dünn |
| BO38 a: Einsätze gestreut gegen genau auf dem Schlag | 1 | genau gewinnt |
| BO39 a: ein Violinkörper gegen drei | 3 | kein Unterschied: ein Körper reicht |
| BO39 a: Viola und Cello mit einem Körper | 6 | „vervielfachtes Instrument“ |
| Gesamteindruck der Phrase | 1 | — |
| gegen die Aufnahmen | 6 | — |

BO37 b war gleichverteilt ±12 Cent. Der Kern streut nur normalverteilt; 6 Cent stehen in der Liste für „enger“ (±12 Cent gleichverteilt haben 6,9 Cent Standardabweichung).

## 4 Stand der Kipppunkte

| Entscheid | Kipppunkt | Stand |
|---|---|---|
| BO36 a | ein ganzes Stück lädt zu lange | **nicht erreicht** (Abschnitt 1) |
| BO36 a | vier Stimmen klingen wie acht | offen bis zum Hören; am Signal klein, aber da |
| BO37 a | verstimmt oder zu dünn | offen bis zum Hören |
| BO38 a | Vorlauf an der Naht nicht sauber lösbar | **nicht erreicht** (S322, 36-9d) |
| BO39 a | Viola oder Cello klingen vervielfacht | offen bis zum Hören; Kontrabass nicht in der Liste |
