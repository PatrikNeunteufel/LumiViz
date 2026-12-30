# Klasse 8, Rohrblatt: Weg der Stärke und Lippe je Taste (37-5)

> **Sitzung:** S325 (2026-12-30), Opus 5.6; Schritt 37-5 des Teilplans 37 (RO4 a).  
> **Stand:** erledigt; RO14 a (Weg der Stärke) und RO15 a (Registerloch) entschieden, im Kern noch nicht gebaut.  
> **Zahlen:** [Kennzahlen](proben/2026-12-30_S325_ansatz_kennzahlen.md), [Lippenkurven](proben/2026-12-30_S325_lippenkurven.tsv).  
> **Gebaut:** nichts in den Bibliotheken; alles steht in den Proben (§8).

## Ergebnis

- **Die vier Einzelrohrblätter spielen ihr Register:** 644 von 645 Tönen (129 Griffe, fünf Stärken, Zungenstoß), nicht nur A♯2 am Tenor im pp.
- **Dem Modell fehlte der Strahl im Registerloch.** Ohne ihn bleibt das zweite Register der Klarinette stumm, mit ihm spricht es an. Eine
  Veröffentlichung hat das 2024 gemessen, und unsere Rechnung trifft ihren Versuch (§1).
- **Stärke ist Druck und Lippe zusammen.** Der Druck allein gibt an den Saxophonen nur 8,4 bis 9,6 LU von pp nach ff (Schwelle 12 bis 18). Schließt
  die Lippe zum pp hin das Blatt, sind es 12,6 bis 13,8 LU. Die Klarinette hält mit beiden (23,3 und 22,7).
- **Offen:** Die Klangfarbe hält RO7 erst in 10 von 22 Gruppen (§4), und ein weicher Ansatz mit dem Atem trifft tief unten oft das falsche Register (§5).

## 1. Der Strahl im Registerloch

In 37-4 hielt sich das zweite Register der Klarinette, sprang aber nicht an. Eine Suche über 200 Lippen änderte das nicht: Von E5 an sprach es bei
mittlerem und hohem Druck fast nie an. Ein größeres oder kleineres Registerloch half dort ebenfalls nicht.

**Quelle:** Szwarcberg, Colinot, Vergez und Jousserand 2024, „Second register production on the clarinet: nonlinear losses in the register hole as the
decisive physical phenomenon“, [arXiv 2404.07540](https://arxiv.org/abs/2404.07540), am Text gelesen. Im engen Loch reißt die Strömung ab, der Strahl
verliert Energie. Der Widerstand wächst mit der Geschwindigkeit v im Loch: ΔZ = K_h · ρ · v / S, mit K_h = 0,5 für scharfe Kanten (ihre Gl. 11, nach
Dalmont u. a. 2002; diese Arbeit selbst ist nicht gelesen).

**Bauart in der Probe:** Das Rohr wird am Registerloch geteilt. Oben ein Zweitor, unten die Reflexion des Rests, dazwischen das Loch mit Masse, Widerstand
und dem Strahlverlust als quadratischem Gesetz. Es bleibt eine Wurzel je Takt, ohne Iteration. Der kleine Reihenanteil des Lochs (K_a) fehlt. Ohne
Strahlverlust gibt das geteilte Rohr dieselbe Tonhöhe wie das ganze: höchstens 2,5 Cent, wo beide dasselbe Regime halten.

**Nachgestellt**, Rohr mit einem Loch, das im laufenden ersten Register aufgeht, 400 zufällige Blätter; Anteil, der ins zweite Register springt:

| Loch | 14 Spieler | linear | mit Strahlverlust | fester Widerstand (10 m/s) |
|---|---|---|---|---|
| 1,0 mm | 0 % | 0 % | 2 % | 7 % |
| 1,5 mm | 86 % | 2 % | 98 % | 70 % |
| 2,4 mm | 100 % | 4 % | 100 % | 100 % |
| 3,0 mm | 100 % | 4 % | 93 % | 94 % |
| 5,0 mm | 100 % | 16 % | 100 % | 99 % |

**An den Instrumenten**, mit den Lippen aus §3, die für den Strahlverlust gesucht sind; Töne im richtigen Register:

| | Klarinette | Sopran | Alt | Tenor | zusammen |
|---|---|---|---|---|---|
| mit Strahlverlust | 165 von 165 | 160 von 160 | 160 von 160 | 159 von 160 | **644** von 645 |
| fester Widerstand (10 m/s) | 165 | 153 | 159 | 159 | 636 |
| linear | 142 | 130 | 143 | 142 | 557 |

Wo beide halten, klingt der feste Widerstand im gehaltenen Ton fast gleich: im Median unter 0,6 LU, an Klarinette und Alt gemessen. Im pp weicht A4 der
Klarinette um 9,4 LU ab.

**Rechenzeit:** Das geteilte Rohr braucht 2,5 % der Echtzeit, dazu kommt die Abstrahlung. Das ganze Rohr braucht mit Abstrahlung 1,5 %. Die Grenze ist 4,6 %.

## 2. Wie gesucht wurde

Je Taste eine Lippe im ff (Schließdruck p_M, Öffnung H, Resonanz, Dämpfung), Blasdruck im pp und im ff, dazu je nach Weg, wie weit die Lippe zum pp hin
schließt und dämpft. Dazwischen läuft alles geometrisch. Schließt die Lippe, bleiben Steife und Masse gleich, und p_M fällt mit der Öffnung.

- **Blasdruck** nach Fuks & Sundberg begrenzt: Klarinette pp 2,2 bis 3,1 und ff 4,2 bis 5,8 kPa; Saxophone pp 1,6 bis 2,7 und ff 3,4 bis 5,0 kPa. Für den
  Sopran gibt es keine Messung, er nimmt den Bereich des Alts.
- **Ziele** aus 37-1: Register, Lautheit mit Neigung und Dynamik, H1 bis H10 und Schwerpunkt im pp, mf, ff, Einschwingen. Dazu kommt ein Preis für Sprünge
  zwischen Nachbartasten.
- **Angenommen**, ohne Quelle: Breite des Blatts 12,5 / 10 / 11,5 / 15 mm (Klarinette, Sopran, Alt, Tenor; belegt ist nur 13,15 mm an der Klarinette),
  Fläche von Sopran und Alt, die Bahn 0,6-mal so steif wie gegeben.
- **A♯2 am Tenor** ist nach der Suche von Hand gesetzt, auf das Mittel der Nachbartasten: Die gefundene Lippe hielt 0,6 s, aber nicht 1 s.

**Falle:** Klingt ein Oberton und klingt der Grundton nur noch ab, liest die Messung weiter die Periode des Grundtons. Deshalb zählt ein Ton nur, wenn der
Grundton im Mundstück höchstens 14 dB unter dem stärksten Teilton liegt.

## 3. Die drei Wege

| | Ziel | a: Druck und Lippe | b: Druck allein | c: Lippe macht auch steifer |
|---|---|---|---|---|
| Töne im Register | alle | 165 / 160 / 160 / 159 | 165 / 160 / 156 / 153 | Alt 155 |
| Dynamik pp nach ff, LU | Klar. 22–30, sonst 12–18 | 23,3 / 12,9 / 13,8 / 12,6 | 22,7 / **9,6 / 8,9 / 8,4** | Alt 12,7 |
| Neigung mf / ff, LU je Oktave | Klar. 3–4,5, sonst −1 bis +3 | 3,6 / 3,4; −0,6 / −0,3; 0,5 / 0,8; **−1,3** / −0,9 | **4,6** / 4,1; −0,5 / 0,5; −0,7 / 0,7; **−1,1** / 0,1 | 0,3 / 0,3 |
| Spanne mf / ff, LU | bis 15 | 2,7 / 3,8; 6,5 / 5,9; 5,6 / 6,5; 5,6 / 6,9 | 4,4 / 3,8; 6,4 / 7,7; 8,0 / 9,1; 8,7 / 8,8 | 5,6 / 5,3 |
| in 120 ms, mf / ff | 85 % | 94 / 100; 100 / 100; 91 / 91; 91 / 100 | alle 100 | 97 / 97 |
| Tonhöhe über die Stärke, Median Cent | klein | 4 / 8 / 12 / 6 | 4 / 35 / 27 / 20 | 7 |
| RO7, Gruppen gehalten | alle | 10 von 22 | 10 von 22 | Alt 2 von 6 (a: 1 von 6) |

Reihenfolge der Werte: Klarinette, Sopran, Alt, Tenor. Die größten Sprünge halten überall (höchstens 10,6 LU im pp).

**Die Kurven** (Weg a) passen zu dem, was Spieler berichten: Vor tiefen Tönen ist die Lippe gelöst, im zweiten Register fester (Guillemain u. a. 2010).

| Stelle, ff | Schließdruck | Öffnung | Resonanz |
|---|---|---|---|
| Tenor, tiefste Tasten | 10 bis 11 kPa | 1,1 mm | 1,2 bis 1,6 kHz |
| Tenor, oben | 5 bis 7 kPa | 0,45 bis 0,6 mm | 1,0 bis 1,2 kHz |
| Alt, erstes Register | 3,6 bis 9,0 kPa | 0,4 bis 0,9 mm | 0,7 bis 1,1 kHz |
| Klarinette, erstes Register | 7 bis 10,5 kPa | 0,47 bis 0,62 mm | 1,4 bis 3,0 kHz |
| Klarinette, zweites Register | 8 bis 12 kPa | 0,25 bis 0,8 mm | 0,9 bis 1,3 kHz |

Mehrere Werte liegen an der Suchgrenze: Öffnung 0,8 mm und Druck 5,8 kPa an der Klarinette, Resonanz 700 Hz und Dämpfung 1,3 am Alt, Resonanz 3 kHz an der
Klarinette. Es ist eine gefundene Lösung, nicht die einzige; der Stimmer in 37-7 sucht am Kern neu.

## 4. Klangfarbe (RO7)

Erlaubt ist eine Größe neben der Schwelle. Anzahl daneben, Weg a:

| | Register 1: pp / mf / ff | Register 2: pp / mf / ff |
|---|---|---|
| Klarinette | 4 / 3 / 1 | 5 / 3 / 1 |
| Sopran | 2 / 1 / 1 | 2 / 1 / 1 |
| Alt | 9 / 1 / 4 | 3 / 2 / 2 |
| Tenor | kein Ziel / 0 / 1 | kein Ziel / 2 / 1 |

- **Klarinette:** Der Schwerpunkt sitzt (ff 3,06 gegen 3,07), H2 liegt 22 bis 24 dB unter H3 (Schwelle 20).
- **Saxophone, zweites Register: H2 ist im mf und ff 6 bis 12 dB zu stark**, an allen dreien. Das liegt nicht an der einzelnen Lippe; Ursache offen.
- **Alt im pp, erstes Register:** zu hell, H3 bis H10 8 bis 17 dB zu stark.

## 5. Gegenproben

| Weg a, Töne im Register | Klarinette | Sopran | Alt | Tenor |
|---|---|---|---|---|
| zwischen den fünf Stärken | 132 von 132 | 125 von 128 | 127 von 128 | 126 von 128 |
| Atem statt Zunge, 50 ms Anstieg | 162 von 165 | 136 von 160 | 152 von 160 | 126 von 160 |

- **Der weiche Ansatz** springt tief unten ins zweite oder dritte Register. Am Tenor halten sich die tiefen Töne, wenn man sie hineinführt; der
  Zustand ist also da, aber der Weg dorthin fehlt. Für den Kern heißt das: gestoßene Töne immer mit Zunge, der Ansatz mit dem Atem braucht eine eigene Lösung.
- **Tiefe Tenortöne** brauchen einen kleinen Druck gegen den Schließdruck (rund 0,4) und ein breites Blatt. Mit 12 mm fielen vier Tasten heraus.

## 6. Entscheide (Patrik S325: RO14 a, RO15 a)

✅ **RO14 a, Weg der Stärke.** a (gewählt): Druck und Lippe. b: Druck allein. c: Druck und Lippe, die das Blatt auch steifer macht. Kippt auf b, wenn die
Dynamik der Saxophone am Kern auch ohne Lippe über 12 LU kommt.

✅ **RO15 a, Registerloch.** a (gewählt): Rohr am Registerloch geteilt, mit Strahlverlust; ergänzt RO13 a für die Griffe mit offenem Registerloch. b: ganzes
Rohr wie nach RO13 a, mit festem Widerstand im Registerloch. Kippt auf b, wenn das geteilte Rohr im Kern über 4,6 % der Echtzeit braucht.

## 7. Was die nächsten Schritte übernehmen

- **37-7 (Kern):** Der Kontakt mit der Bahn muss implizit laufen; sehr leichte Blätter liefen in der Probe davon (10 von 640 Lippen). Stimmer je Taste mit
  den Kurven als Start. Ansatz mit dem Atem (§5).
- **Klangfarbe:** H2 der Saxophone im zweiten Register, pp des Alts, mf der Klarinette (§4).
- **Bezugsmasse des Kegels:** Sopran und Alt 0,30 m ohne Faktor (Alt höchstens 1,5 Cent und 0,11 dB, Sopran 0,3 Cent), Tenor wie in 37-4.
- **Stimmung:** Die Klarinette ist um 6 mm gekürzt, für die Nachgiebigkeit des Blatts. Sie liegt damit im Median bei −9 Cent, die Saxophone bei −5 bis −11.

## 8. Proben

- [Registerloch](proben/2026-12-30_S325_registerloch.cpp) mit [Kopf](proben/2026-12-30_S325_registerloch.hpp): `split`, `experiment`, `time`, `clarinet`, `tenor`; je bis 30 s.
- [Suche des Ansatzes](proben/2026-12-30_S325_ansatz.cpp) mit [Kopf](proben/2026-12-30_S325_ansatz.hpp): `search`, `holes`; je rund 35 s.
- [Lippentafel und Wegsuche](proben/2026-12-30_S325_lippentafel.cpp): Tafel rund 50 s je Instrument, `path` rund 2 bis 3 min je Weg, `lips`, `low`, `check`.
- [Ziele und Prüfung](proben/2026-12-30_S325_ansatz_ziele.py): `targets` aus der Tabelle von 37-1, `check` gegen die Schwellen.
- Gebaut mit [diesem Skript](proben/2026-12-30_S325_zeitschritt_bau.bat).
