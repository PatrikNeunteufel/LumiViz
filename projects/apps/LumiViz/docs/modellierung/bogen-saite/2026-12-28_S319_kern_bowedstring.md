# Der Kern `bowedString` und seine Zielgrößen (36-7)

> **Datum:** 2026-12-28 (Session 319, Opus 5.6)  
> **Stand:** gebaut nach BO18 a bis BO22 a, neu gestimmt; Kraftgrenzen bleiben (BO24 a, §5b), Abstrahlung je Band nach BO25 a gebaut (S320); §4 und §5 zeigen den Stand davor  
> **Programme:** Messfälle in `tests/reference/ReferenceTests/test_InstrumentModelsBow.cpp`, Messkette `proben/2026-12-26_S311_ziele_messung.cpp`,
> Auswertung `proben/2026-12-28_S319_kern_auswerten.py`, `…_S319_optionen.py`, `…_S319_versatz_je_band.py`, `…_S319_kraft_je_staerke.py`  
> **Tabellen:** [alle Zielgrößen je Saite und Stärke](proben/2026-12-28_S319_kern_ziele.md)

## 1 Was gebaut ist

- **Reibung** (`bow/ThermalFriction`, BO6 a): Die Reibung im Beharrungszustand steht in einer Tafel, die von der Kraft nicht abhängt; je Takt
  löst ein Newton-Schritt mit Einschachtelung. Gegen den Löser der Probe an 179 Fällen: bei 96 kHz 4 Fälle anders (Helmholtz ja oder nein),
  Teiltöne 1 bis 10 im Median 0,00 dB, 95 % unter 0,10 dB.
- **Bogen** (`bow/Bow`): Weg der Stärke, Ansatz, Bogenwechsel, Abheben, Schwankung, Steuerung alle 32 Takte bei 48 kHz.
- **Kern** (`bow/BowCore`): Tafel mit Quellen, vier Vorlagen, laufende *expression*, *pitch*, *vibrato*. Der Körper gehört in den Auftrag.
- **Stimmer** (`InstrumentMeasure/BowTuning`): je Saite und Taste die größte Stärke, die hält und anspricht, und der Weg bis pp. Alle 416 Tasten
  in 11 Minuten auf 11 Threads.

**Der gestimmte Weg gilt nur für den Körper, mit dem er gestimmt ist**, weil die kleinste Bogenkraft von den Moden am Steg abhängt. Die Werte
tragen deshalb eine Prüfzahl des Körpers; mit einem anderen Körper meldet der Wächter den Weg als veraltet, und der Stimmer lehnt ab.

## 2 Zwei Fehler, die erst am Kern sichtbar wurden

- **Lücken zwischen den Stufen:** Die App spielt auch Stärken zwischen den fünf gestimmten. Dort hielten anfangs 18 von 408 Tönen nicht, weil
  benachbarte Stufen auf weit auseinanderliegende Abstände auswichen. Jetzt gilt: lauter ist nie weiter vom Steg, und der Punkt in der Mitte
  zwischen zwei Stufen muss auch ansprechen.
- **Bogenwechsel:** Der Weg, den Anfahren und Bremsen kosten, war nicht abgezogen. Der Wechsel kam bis 0,4 s zu spät, und Noten mit einem
  Strich kehrten am Ende noch um. Jetzt dauern alle Striche einer Note gleich lang.

## 3 Wächter, Raten, Rechenzeit

| | Violine | Viola | Cello | Kontrabass |
|---|---|---|---|---|
| Eine Gleitphase je Periode, jede Taste jeder Saite bei 0, −4, … −20 dB | 624 / 630 | 610 / 618 | 615 / 618 | 626 / 630 |
| davon spricht rechtzeitig an (BO4 a: 85 %) | 624 | 608 | 614 | 624 |
| findet nach dem Bogenwechsel zurück, jede dritte Taste | 34 / 35 | 34 / 35 | 35 / 35 | 34 / 35 |
| hält bei 44,1 / 48 / 96 kHz, jede vierte Taste | 25 / 26 / 25 von 27 | 26 / 26 / 26 von 26 | 26 / 26 / 26 von 26 | 27 / 27 / 27 von 27 |
| Pegel gegen 48 kHz, größte Abweichung | 0,21 dB | 0,15 dB | 0,15 dB | 0,03 dB |
| Rechenzeit vor BO22 a, höchster Wert aus zwei Läufen (Grenze 4,6 %) | 3,1 % | 3,3 % | 3,9 % | 3,8 % |
| mit Vibrato, Expression und Schwankung | 3,4 % | 3,7 % | 4,3 % | 4,2 % |

Stand nach BO22 a: 2475 von 2496 Tönen halten, vorher 2477. Die 21 Töne, die nicht halten, stehen mit Taste und Stufe in `werte/bow_known.txt` (Kontrabass: neben seinem Körper). **Die Rechenzeit hielt vor BO22 a, der
Kipppunkt von BO10 a griff nicht.** Danach, auf ruhigerem Rechner
abwechselnd mit dem alten Weg gemessen: höchstens 3,3 %, mit Vibrato, Expression und Schwankung 3,9 %, alt und neu gleich.

## 4 Zielgrößen aus 36-2 am Kern

Gemessen über den Weg der App mit Körper, jede Taste bei vier Stärken (pp, −18, −9, 0 dB), mit demselben Messprogramm wie die Aufnahmen. Die Tabelle
steht auf dem Stand vor BO22 a, aus ihr folgte der Entscheid; der Stand danach folgt in §5a und in der Tabelle je Saite.

| Zielgröße | Ergebnis |
|---|---|
| **Ansatz** (BO4 a) | hält an allen vier |
| **Dynamik** pp → ff (BO3-1 a, 14 bis 27 LU) | Median Violine 16,9, Viola 16,4, Cello 15,8, **Kontrabass 12,3**; unter 14 LU liegen 13 / 21 / 25 / **73 %** der Tasten |
| **Lautheit** über den Umfang (BO2 a) | hält in 4 von 12 Reihen: Violine −18 dB und ff, Cello −18 dB, Kontrabass −18 dB. Größte Überschreitung: Sprung Violine mf 15,4 statt 12 LU (Tasten 99 / 102), Cello mf 15,1 (43 / 46) |
| **Klangfarbe** (BO3 a) | **13 von 48 Gruppen halten**; echte Instrumente 93 % |
| **Schwankung** im gehaltenen Ton | 21 von 24 Verhältnissen in 0,8 bis 1,25; darunter Viola pp 0,77 und Cello pp 0,69 (Pegel), Cello ff 0,68 (Tonhöhe) |
| **Geräusch** zwischen den Teiltönen | keine Schwelle; der Kern liegt in 8 bis 16 kHz 8 bis 17 dB unter den Aufnahmen (ein Bogengeräusch ist nicht gebaut) |

Die Lautheit ist über die zwei Hörorte des Körpers gemittelt, BO2 a meint 16. Die Dynamik reicht nur bis zur leisesten Stärke, die der Bogen spielt;
darunter macht die App mit dem Pegel weiter.

### Woran die Klangfarbe hängt

1. **An der Stärke:** Bei H5 bis H10 ist das pp zu hell und das ff zu dunkel. Von pp nach ff kippt der Kern gegen die Aufnahmen um −4,4 dB (Violine),
   −7,2 (Viola), −8,4 (Cello) und −6,0 dB (Kontrabass).
2. **An der Frequenz:** Ein fester Versatz je Instrument, für alle Stärken gleich. Der Viola fehlen bei 4 kHz rund 5 dB, dem Kontrabass bei 2 bis 4 kHz 5
   bis 9 dB, bei 0,5 kHz hat er rund 5 dB zu viel. Das ist die Abstrahlung der Körper aus 36-5, die ohne Saite und Bogen geschätzt wurde.

## 5 Fassungen für die Klangfarbe

Neu gestimmt an jeder vierten Taste und an denselben Tasten verglichen. „Kraft“ ist das Vielfache der kleinsten Helmholtz-Kraft bei pp · p · mf · f · ff.

| | a heute (BO18 a) | b Kraft je Stärke | c dazu weiterer Weg des Abstands | d wie b, Kraftgrenze Cello 6 N, Kontrabass 12 N |
|---|---|---|---|---|
| Kraft | 2 · 2 · 2 · 2 · 2 | 1,4 · 1,7 · 2 · 2,8 · 4 | wie b | wie b |
| Abstand 1 / β | 7,5 · 9,5 · 12,5 · 15,5 · 19,5 | wie a | 5,5 · 7,5 · 11 · 16 · 24 | wie a |
| hält, alle Stufen | 99 % | 700 / 708 | 700 / 708 | 701 / 708 |
| Kippen H5–H10, Violine / Viola / Cello / Kontrabass | −2,9 / −6,3 / −8,1 / −5,9 dB | −0,7 / −3,4 / −6,9 / −4,1 | +1,7 / −2,7 / −6,9 / −2,3 | −0,8 / −3,4 / −6,3 / −4,9 |
| BO3 a, Gruppen von 48 | 7 | 7 | 9 | 10 |
| dieselben, wenn der Versatz je Band wegfiele (ohne Schwerpunkt) | 21 bis 24 | 27 | 23 | 22 |
| Dynamik Median | 16,6 / 16,1 / 15,4 / 11,9 LU | 17,6 / 16,6 / 16,1 / 13,3 | 17,0 / 16,1 / 15,9 / 13,5 | 17,4 / 16,5 / 16,6 / 14,2 |

- **Streuung:** Derselbe Weg zweimal gemessen (Violine und Viola in b und d, nur die Schwankung anders) ändert die Zahl der Gruppen um bis zu
  2. Unterschiede dieser Größe entscheiden nichts, das Kippen schon.
- **Bloßes Skalieren ohne neues Stimmen** (Kraft 0,7 bis 2, Abstand 1,3 bis 0,7) ließ 2 bis 20 % der Töne brechen und zählt nicht.
- **Zur Kraft gibt es eine Messung, die dagegen spricht:** Askenfelt 1988 findet an der Violine über die Stärke einen gleichen Sicherheitsfaktor; gegen
  die kleinste Kraft des Modells sind es 2,0 bis 2,6 zwischen piano und forte. pp und ff selbst sind dort nicht nach diesem Verhältnis ausgewertet.
- **Kraftgrenzen:** 4 N am Cello und 8 N am Kontrabass sind gesetzt. Die einzige Zahl aus einer Quelle ist 1,15 bis 3,5 N beim Ansatz am Cello
  („üblich“, Lampis u. a. 2024); für den Kontrabass gibt es keine.

## 5a Nach dem Entscheid BO22 a

Fassung b ist eingetragen, alle 416 Tasten sind neu gestimmt (9 Minuten) und gemessen:

| | vorher (BO18 a) | nach BO22 a |
|---|---|---|
| Kippen H5–H10 von pp nach ff, Violine / Viola / Cello / Kontrabass | −4,4 / −7,2 / −8,4 / −6,0 dB | **−2,0 / −3,3 / −6,9 / −3,9 dB** |
| Dynamik Median | 16,9 / 16,4 / 15,8 / 12,3 LU | **17,8 / 17,1 / 16,4 / 13,2 LU** |
| Tasten unter 14 LU | 13 / 21 / 25 / 73 % | **11 / 13 / 20 / 55 %** |
| BO3 a, Gruppen von 48 | 13 | 11 |
| dieselben ohne Schwerpunkt | 15 | 13 |
| … wenn der Versatz je Band wegfiele (Obergrenze) | 30 | **38** |
| … Korrektur ohne die geprüfte Saite angepasst | 20 | **26** |
| Lautheit über den Umfang (BO2 a), Reihen von 12 | 4 | 5 |
| Schwankung, Verhältnisse in 0,8 bis 1,25 von 24 | 21 | 19 |

- **Die Kraft tut, was sie sollte:** Der Klang kippt weniger, die Dynamik wächst an allen vier. Die Zahl der Gruppen nach BO3 a steigt nicht (13 → 11, in der
  Streuung von 2), weil der feste Versatz je Band sie bestimmt.
- **Der Versatz je Band ist jetzt die größte Abweichung:** Ohne ihn hielten bis zu 38 statt 30 Gruppen. Mit einer Korrektur, die die geprüfte Saite nicht
  kennt, sind es 26. Der Viola fehlen bei 4 kHz rund 5 dB, dem Kontrabass 9 dB; bei 0,5 kHz hat er 4,5 dB zu viel.
- **Der Kontrabass bleibt zu flach:** 13,2 LU im Median, 55 % der Tasten unter 14 LU. Bekannte Abweichung (BO24 a).
- **Schwankung:** neu außerhalb liegen Viola ff (Pegel 1,26), Cello pp (Tonhöhe 1,26) und Kontrabass pp (Pegel 0,77), alle knapp. Nicht nachgestellt.

## 5b Kraft und Kraftgrenzen nach der Recherche

Bericht: [bs24](recherche/2026-12-28_S319_bogenkraft_werkbank_bs24.md) (Kopf: was gegengelesen ist).

**BO22 a hat jetzt einen Beleg an der Violine.** Askenfelt 1988, Abb. 5, misst ein Crescendo von pp nach ff mit der Kraft in N, bei halbiertem Abstand
und dreifacher Geschwindigkeit, also fast dem Weg nach BO18 a:

| Tiefste Violinsaite | pp | ff | Faktor |
|---|---|---|---|
| Askenfelt, ein Spieler | 0,3 bis 0,7 N | rund 2,6 N (Aufstrich), mindestens 3 N (Abstrich) | 3,7 bis 9, im Abstrich eher mehr |
| Kern, überall das Doppelte (vorher) | 0,38 N | 1,50 N | 4,0 |
| Kern nach BO22 a | 0,26 N | 3,00 N | 11,3 |

Im ff trifft der neue Weg, der alte gab die Hälfte. Im pp liegt der neue an der Untergrenze. Es ist ein Spieler mit zwei Strichen, und die Saite nennt die Quelle
nicht (nach dem Notenbild die tiefste).

**Kraftgrenzen:** Am Cello gibt ein Cellist im Martelé Spitzen um 4 N, aber auf einem Messaufbau mit kurzer Saite (Ó Néill u. a. 2025); eine Streichmaschine
kommt mit dem Cellobogen bis 5 N, begrenzt durch dessen Steife (Mores 2015). Für den Kontrabass gibt es keine Zahl. Einziger Anhalt: Sein Bogen wiegt zwei- bis
dreimal so viel wie der der Violine (Guettler 2002). Die Grenze bestimmt das ff: Nach BO22 a liegen dort am Cello 79 bis 100 % der Tasten jeder Saite auf 5 % an ihr, am
Kontrabass 43 bis 96 %. Gestimmt an jeder vierten Taste, Kraft nach BO22 a:

| Grenze Cello / Kontrabass | 4 / 8 N (heute) | 5 / 10 N | 6 / 12 N |
|---|---|---|---|
| Dynamik Median | 16,1 / 13,3 LU | 16,1 / 13,9 | 16,6 / 14,2 |
| Kippen H5–H10 | −6,9 / −4,1 dB | −6,6 / −5,3 | −6,3 / −4,9 |
| BO3 a, Gruppen von 12 je Instrument (Streuung 2) | 4 / 1 | 6 / 1 | 6 / 2 |
| hält im Wächter, Cello von 174 / Kontrabass von 180 | 172 / 179 | 174 / 178 | 173 / 179 |

Mehr Kraft ändert wenig. Die Aufnahmen des Kontrabasses liegen bei 10,3 und 23,4 LU (Median je Sammlung); die 13,2 LU des Kerns liegen dazwischen.

**BO24 a:** Es bleibt bei 4 und 8 N. Die 8 N sind eine bekannte Annahme.

## 6 Was offen ist

- **Abstrahlung je Band** der Körper aus 36-5 am Kern (§5a): mit BO25 a gebaut (S320), 28 statt 11 von 48 Gruppen halten BO3 a ([Bericht](2026-12-28_S319_abstrahlung_je_band.md) §7).
- Creator und `InstrumentTuneTool` geben dem Stimmer noch keinen Körper mit. Solange es kein `.lvinst` mit diesem Kern gibt, ruft ihn dort nichts; das
  gehört zu 36-8 und 36-10.
- Nicht gehört: der Klang, der Bogenwechsel.
- **Kontrabass:** Weg, Abdrücke und bekannte Abweichungen sind mit den Messdaten von Rau u. a. gerechnet und liegen neben dem Körper außerhalb des Repos
  (BO16 a). Ohne `LUMIVIZ_EXTRA_BODIES` lassen die Tests ihn aus und sagen es.
