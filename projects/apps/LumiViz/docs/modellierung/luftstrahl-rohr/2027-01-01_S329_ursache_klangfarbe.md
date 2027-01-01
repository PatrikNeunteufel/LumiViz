# Klasse 9, Luftstrahl: Ursache der Klangfarbe an der Querflöte (38-4, FL20 a)

> **Sitzung:** S329 (2027-01-01), Fable 5.2; Teilschritt „Ursache der Klangfarbe im pp“ aus 38-4.  
> **Stand:** Die Hauptursache ist belegt, der Rest eingegrenzt. FL21 a, FL22 a, FL23 a entschieden (§8).  
> **Davor:** [Weg der Stärke](2027-01-01_S328_weg_der_staerke.md) (FL19 a, FL20 a).  
> **Gebaut:** nichts in den Bibliotheken; neue Schalter stehen in den Proben (§9), mit den Vorgaben rechnen sie wie vorher.

## Ergebnis

- **Hauptursache: Der Faktor 0,145 steht auf der falschen Seite der Sättigung.** Er verkleinert seit FL16 a die gesättigte Quelle. Damit spielt
  das Modell 20 bis 27 dB leiser als die moderne Querflöte der TU Berlin, und allein die Sättigung des Strahls begrenzt den Ton.
- **Steht der Faktor auf der Auslenkung des Strahls**, bleibt die kleine Verstärkung der Schleife gleich, und die Quelle trägt den ganzen Strahl.
  Dann liegt das ff 5 bis 10 dB unter der TU-Messung, H2 im ersten Register stimmt (−2 statt −18 dB), der Ansatz im pp fällt von 238 auf 158 ms.
- **Querflöte:** 18 statt 35 Werte der Klangfarbe liegen daneben, alle 185 Töne bleiben im Register, die Dynamik hält (10,8 LU). Nach FL12 a halten
  weiter nur 1 bis 2 von 9 Gruppen: In fast jeder liegen noch zwei Werte daneben.
- **Altflöte:** 8 von 8 Gruppen halten (vorher 5), die Dynamik hält (10,5 statt 9,1 LU).
- **Was bleibt:** H3 liegt im zweiten Register 6 bis 9 dB und im pp des ersten 6 dB zu hoch. Form der Sättigung, gekrümmte Kante, Verlust über
  1 kHz, Resonanzen und Messkette sind mit Zahlen ausgeschlossen (§4).
- **Nicht ausgeschlossen ist der Ort der Mikrofone.** Die Richtung verschiebt die Teiltöne je Register um bis zu 17 dB gegen das Mittel über alle
  Richtungen, mit dem das Modell rechnet (§5).
- **Volksflöte, Altblockflöte und die Spieler nach Fletcher** rechnen mit dem verschobenen Faktor wie vorher (§6).

## 1. Die Schleife am klingenden Ton

Die Probe `loop` nimmt einen Ton des Wegs b aus S328 und zerlegt ihn: Auslenkung des Strahls an der Kante gegen seine Halbbreite b, kleine
Verstärkung der Schleife je Teilton, Teiltöne des Flusses mit und ohne Rückwirkung der Obertöne auf den Strahl.

| Querflöte, Weg b aus S328 | pp | ff |
|---|---|---|
| Auslenkung gegen die Halbbreite b (C4 bis G6) | 1,3 bis 3,2 | 2,8 bis 5,9 |
| kleine Verstärkung der Schleife am Grundton | 1,5 bis 2,9 | 2,6 bis 6,1 |
| Fluss, H2 gegen H1 (C4, G4, C5) | −24, −24, −20 dB | −26, −27, −25 dB |

- **Der Strahl ist schon im pp voll gesättigt.** Er schwingt um zwei bis drei Halbbreiten über die Kante. Die Stärke kommt im Modell allein aus der
  Größe der Quelle, nicht aus dem Grad der Sättigung. Deshalb bleiben die ungeraden Teiltöne im pp stark.
- **Ein Zielen von 0,2 Halbbreiten erzeugt kaum gerade Teiltöne**, wenn der Strahl um fünf Halbbreiten schwingt. Deshalb fehlt H2.
- Die Rückwirkung der Obertöne auf den Strahl ändert H3 um höchstens 4 dB. Sie ist nicht die Ursache.

## 2. Hauptursache: der Ort des Faktors 0,145

Price u. a. 2015 brauchen den Faktor g = 0,145 an der linearen Antwort des Strahls (Gl. 10). FL16 a hat ihn auf die Quelle gesetzt. Für kleine Wellen
ist das dasselbe. Für den klingenden Ton nicht: Auf der Quelle verkleinert er auch den Fluss des voll ausgelenkten Strahls auf ein Siebtel.

**Messung gegen außen:** Schallleistung der modernen Querflöte aus der Tabelle der TU Berlin (32 Mikrofone, je Ton pp und ff), umgerechnet auf den
Pegel in 1 m im freien Feld (Leistung − 11 dB). Modell minus Messung, Median je Register:

| | ff, Register 1 / 2 / 3 | pp, Register 1 / 2 / 3 |
|---|---|---|
| Faktor auf der Quelle (FL16 a), Weg b aus S328 | −20 / −21 / −24 dB | −27 / −25 / −21 dB |
| Faktor auf der Auslenkung, neuer Weg (§3) | −5 / −8 / −10 dB | −15 / −12 / −6 dB |

Die TU-Flöte hat von pp nach ff nur 6 dB, das Modell nach FL11 a 11 LU. Deshalb liegt das pp weiter unter der Messung als das ff.

**Gegenprobe in beide Richtungen**, ohne neue Suche (derselbe Weg b, nur der Ort des Faktors): Der Pegel steigt um 10 bis 13 dB, H2 im ersten Register
im ff von −22 auf −16 dB, 184 von 185 Tönen bleiben im Register. Zurück auf die Quelle gestellt, rechnet die Probe Zahl für Zahl wie in S328.

**Zufallsproben** (28 000 Töne an sieben Tasten, wie in S328 §4): Der gemeinsame Preis aus Klangfarbe, Lautheit und Ansatz fällt von 209 auf 112.
Das Strahlgesetz frei zu geben bringt danach nichts mehr (111; in S328 209 → 160). Töne, die die Klangfarbe ihrer Stärke halten, gibt es in 14 statt
6 von 21 Feldern (Taste mal Stärke), und sie liegen bei 50 bis 82 dB statt bei 29 bis 54 dB.

**Warum das auch den Ansatz und die Dynamik richtet:** Mit dem ganzen Strahl als Quelle wird der Verlust an der Kante (½ρ(v / 0,6)²) wirksam. In S328
war er wirkungslos, weil der Fluss zehnmal zu klein war. Jetzt begrenzt er den Ton mit.

## 3. Der Weg der Stärke im neuen Zustand

Gesucht wie in S328: Raster, Suche auf dem Raster, Nachsuche am Zeitschritt, Lippenrohr auf die Tonhöhe. Pegelziel am ff von C5: −21 dB re 1 Pa
(73 dB in 1 m) an der Querflöte, −17,5 an der Altflöte.

| Querflöte | Schwelle | S328, Weg b | neu, Öffnung allein | neu, Druck und Öffnung | neu, dazu Zielen beweglich |
|---|---|---|---|---|---|
| Töne im Register | 185 | 185 | 185 | 185 | 185 |
| Dynamik pp nach ff, LU | 10–16 | 10,2 | 11,3 | 10,9 | 10,8 |
| Neigung mf / ff, LU je Oktave | 5–8 | 6,1 / 5,4 | 6,8 / 5,8 | 6,4 / 5,5 | 6,7 / 5,3 |
| Spanne pp / mf / ff, LU | 18 / 15 / 15 | 13,4 / 2,8 / 3,9 | 6,4 / 5,2 / 5,6 | 5,5 / **15,6** / 6,2 | 6,1 / 7,3 / 6,5 |
| in 150 ms, mf / ff | 85 % | 95 / 100 % | 95 / 97 % | 89 / 97 % | 89 / 95 % |
| Ansatz im pp, Median | – | 238 ms | 232 ms | 208 ms | 158 ms |
| H2 im ersten Register, mf / ff gegen Ziel | ±3 dB | **−16 / −18** | **−7 / −8** | **−6 / −6** | **−5** / −2 |
| H3 im pp, Register 1 / 2 gegen Ziel | ±3 dB | **+5 / +10** | **+4 / +8** | **+4 / +8** | **+6 / +8** |
| Werte der Klangfarbe daneben (von 81) | – | 35 | 28 | 23 | 18 |
| Gruppen gehalten | 9 | 1 | 1 | 2 | 1 |
| ff zu pp im Median: Druck / Öffnung | – | 1 / 1,68 | 1 / 2,04 | 1,24 / 2,05 | 1,15 / 1,97 |

- Fett: Schwelle verfehlt. G♯6 fällt im p gegen H6 um 17 LU ab (Zielen beweglich), mit Druck und Öffnung allein auch im mf um 15,6 LU.
- Das Zielen wandert von pp nach ff im Median um 0,22 Halbbreiten nach außen.

| Altflöte | Schwelle | S328, Weg b | neu, Zielen beweglich |
|---|---|---|---|
| Töne im Register | 185 | 185 | 185 |
| Dynamik pp nach ff, LU | 10–16 | **9,1** | 10,5 |
| Neigung mf / ff | 5–8 | 6,1 / 6,0 | 6,6 / 6,2 |
| Spanne pp / mf / ff, LU | 18 / 15 / 15 | 15,2 / 3,8 / 5,7 | **30,8** / 6,9 / 4,7 |
| in 150 ms, mf / ff | 85 % | 95 / 97 % | 97 / 97 % |
| Klangfarbe, Gruppen gehalten | 8 | 5 | 8 |

Die Spanne im pp der Altflöte bricht wie in S328 an F♯6 und G6 ein.

## 4. Die Punkte des Auftrags

Die Punkte 1, 2 und 4 an einem Weg des neuen Zustands aus der ersten Suche, der Wirbelverlust am Weg aus §3, alle ohne neue Suche. „H3“ ist Modell
minus Aufnahmen, Median über die Tasten je Register.

| Punkt | Probe | Zahl | Urteil |
|---|---|---|---|
| 1. Form der Sättigung | y / (1 + \|y\|^p)^(1/p) mit p = 1,5 (weich) und p = 6 (hart) statt tanh | H3 im zweiten Register +7 bis +11 (weich), +10 bis +13 (hart), +9 bis +11 (tanh) | ausgeschlossen: höchstens 2 dB |
| 2. Gekrümmte Kante | Strahl in neun Streifen über die Breite, Kante als Ellipse 12 × 10 mm, Tiefe 5 und 2,5 mm | H3 im pp des ersten Registers +7,7 und +8,0 statt +8,3; im zweiten +12 und +9; 109 und 128 von 185 Tönen im Register | ausgeschlossen als Ursache; kostet das Register |
| 3. Ort der Mikrofone | Fernfeld in fünf Richtungen gegen das Mittel über alle (§5) | H2 gegen H1 −17 bis +8 dB, H3 gegen H1 −5 bis +8 dB je Register | **nicht ausgeschlossen** |
| 4. Verlust über 1 kHz | Tiefpass erster Ordnung auf dem Strahl, 1,5 und 4 kHz | H3 im zweiten Register +7,5 bis +12 und +9 bis +13; 143 und 159 von 185 im Register | ausgeschlossen |
| 5. Messkette | acht Töne des Modells als WAV durch den Auswerter der Aufnahmen | H1 bis H6 auf 0,1 dB gleich, bis zum Rauschboden der Datei | ausgeschlossen |
| dazu: Resonanzen | \|Z\| an den Teiltönen des gespielten Minimums gegen die Messung der UNSW, 18 Griffe | Modell minus Messung im Median −0,5 bis +2,9 dB für H2 bis H6 | ausgeschlossen |
| dazu: Wirbelverlust an der Kante | 2,4-fach und 0,36-fach | 2,4-fach: H3 im zweiten Register +5 bis +7, Pegel im ff −13 dB gegen die TU; 0,36-fach: +8 bis +11, Pegel +1 / −4 / −7 dB | tauscht Pegel gegen Reinheit |

- **Warum die Form der Sättigung nichts ändert:** Der Ton schwingt so weit aus, bis die Sättigung die Verstärkung der Schleife auf eins drückt. Wie
  viele Obertöne dabei entstehen, folgt aus dem Überschuss der Verstärkung, kaum aus der Form der Kennlinie.
- **Zu Punkt 5:** Die Aufnahmen haben einen Boden. H8 im pp des dritten Registers (Ziel −51 dB) liegt dort; dass das Modell 18 bis 24 dB darunter
  bleibt, ist kein Fehler des Modells.
- **Zum Wirbelverlust:** S328 hat ihn zu Recht als wirkungslos gefunden, aber im alten Zustand. Im neuen ist er die einzige geprüfte Größe, die H3
  bewegt, und sie kostet Pegel.

## 5. Was bleibt

**H3 folgt im Modell dem Pegel** (Korrelation 0,75 bis 0,91 je Taste in den Zufallsproben). Reine Töne gibt es, aber nur leise. Gegen die Aufnahmen:

| Modell (Median der Gruppe) minus Ziel, Weg mit beweglichem Zielen | H2 | H3 | H4 | H5 |
|---|---|---|---|---|
| Register 1, pp / mf / ff | −2 / −5 / −2 | **+6** / +2 / −1 | +7 / +6 / +6 | +1 / −1 / +2 |
| Register 2, pp / mf / ff | +1 / 0 / −1 | **+8 / +6 / +9** | +3 / 0 / +5 | +4 / +2 / +4 |
| Register 3, pp / mf / ff | −3 / −5 / −4 | 0 / −2 / +1 | +2 / −2 / +5 | +4 / +2 / +4 |

Drei Dinge können das tragen, keines ist mit den vorhandenen Aufnahmen zu trennen:

1. **Die Aufnahmen stehen an einem Ort, das Modell mittelt über alle Richtungen.** Mund und erstes offenes Loch strahlen im ersten Register bei
   ungeraden Teiltönen gleichphasig, bei geraden gegenphasig; im zweiten Register umgekehrt. Fernfeld des Modells gegen sein Mittel, Median je Register:

   | Richtung zur Rohrachse | Register 1: H2 − H1, H3 − H1 | Register 2 | Register 3 |
   |---|---|---|---|
   | 90° (quer) | −16,6, +0,3 dB | +7,6, +6,9 | +5,7, +8,3 |
   | 60° | +2,2, −2,8 | −7,9, −0,2 | +1,4, +3,0 |
   | 120° | +2,1, −3,3 | −7,4, −1,9 | +4,1, +1,1 |
   | 30° | +5,2, +7,5 | +2,8, +1,5 | +0,9, −4,8 |
   | 150° | +5,2, +7,4 | +2,6, −2,9 | −2,9, −1,0 |

   Iowa und TinySOL liegen an einzelnen Tasten bis 20 dB auseinander (G4 pp, H2: −7 gegen −27 dB). Keine der fünf Richtungen erklärt aber −8 dB an
   H3 im zweiten Register. Der Ort allein ist es also nicht.
2. **Pegel und Reinheit hängen am selben Verlust.** Mit schwächerem Wirbelverlust trifft das Modell den Pegel der TU-Flöte, mit stärkerem die Reinheit
   von Iowa und TinySOL. Ob deren Spieler leiser spielen als der der TU, ist unbekannt: Iowa und TinySOL sind nicht geeicht.
3. **Der Spieler.** Fletcher 1975 (S. 235) findet den Abfall der Obertöne im leisen Spiel „much more pronounced“ bei den zwei Spielern, die dafür
   den Druck senken. Der neue Weg senkt ihn im Median nur auf das 1 / 1,15-Fache.

**Was das trennt:** die Aufnahmen der modernen Querflöte der TU Berlin (473 MB, 32 Mikrofone, geeicht, pp und ff je Ton). Aus ihnen folgen Teiltöne im
Mittel über die Richtungen und der Pegel an denselben Tönen. Geladen am 2027-01-01 (FL22 a, 75 Töne als SOFA, nur lokal unter
`…\cmake\samples\Klasse 9 - Luftstrahl-Rohr\TU_Berlin_Weinzierl_DepositOnce19858\`), noch nicht gemessen.

## 6. Gegenproben an den drei Flöten

| | Faktor auf der Quelle (FL16 a) | Faktor auf der Auslenkung |
|---|---|---|
| Volksflöte, Griffe mit Druckfenster | 17 von 17 | 17 von 17 |
| Altblockflöte, Töne im Register bei 0,7- bis 1,4-fachem Druck | 27 von 27 | 27 von 27 |
| Altblockflöte, Tonhöhe im ersten / zweiten Register | −32 ± 12 / −15 ± 10 Cent | −15 ± 15 / −16 ± 10 Cent |
| Querflöte, vier Spieler nach Fletcher am gemessenen Druck | 59 von 84 | 58 von 84 |
| Querflöte, Griffe bei 0,7- bis 1,4-fachem Druck | 37 von 37 | 37 von 37 |

## 7. Grenzen

- **Der Faktor selbst bleibt unerklärt.** Price nennt sein Strahlmodell halb-empirisch. Hier ist nur sein Ort entschieden worden, an einer Messung
  des Pegels.
- **Der Pegel der TU ist die einzige geeichte Größe**, und von einem Spieler. Das ff des Modells liegt 5 bis 10 dB darunter.
- **Die Wege sind gefundene, nicht die einzigen.** Der Stimmer sucht am Kern neu (38-7).
- **Nicht gerechnet:** weicher Ansatz, Tonhöhe über die Stärke bei fester Lippe und die Blockflöte über ihr Druckfenster im neuen Zustand; der Anteil
  des Faktors zwischen Quelle und Auslenkung (nur die zwei Enden).
- **Gekrümmte Kante und Tiefpass** sind ohne neue Suche geprüft. Sie ändern H3 dort nicht, wo Töne im Register bleiben.

## 8. Haltepunkt

✅ **FL21 a, FL22 a, FL23 a** (Patrik S329, 2027-01-01).

**FL21, Ort des Faktors 0,145.** a (Empfehlung): auf der Auslenkung des Strahls, die Quelle trägt den ganzen Strahl; Pegel der TU Berlin als Zielgröße
der Klasse. b: auf der Quelle wie in FL16 a, Klangfarbe und Pegel als bekannte Abweichung.

**FL22, der Rest an H3.** a (Empfehlung): die Aufnahmen der modernen Querflöte der TU Berlin laden (473 MB) und die Ziele der Klangfarbe daran neu
messen, vor 38-5. b: weiter mit 38-5, H3 als bekannte Abweichung bis zum Kern. c: die Ursache ohne neue Daten weitersuchen.

**FL23, Weg der Stärke im neuen Zustand** (ändert FL19 a, falls FL21 a): a (Empfehlung): Druck, Öffnung und Zielen laufen mit der Stärke.
b: Öffnung allein wie FL19 a.

## 9. Proben

- [Ursache der Klangfarbe](proben/2027-01-01_S329_klangfarbe_ursache.cpp): `loop` (Schleife je Ton), `impedance` (\|Z\| je Griff), `mic` (Richtungen),
  `wave` (Töne als WAV für den Auswerter der Aufnahmen); alles andere reicht sie an die Probe des Wegs weiter.
- Neue Schalter, alle mit Vorgabe „aus“: im [Prüfstand](proben/2027-01-01_S327_strahl_volksfloete.cpp) `inside` (Faktor auf der Auslenkung), `shape`,
  `lowpass`, `strips` mit `edgeA`; in der [Probe des Wegs](proben/2027-01-01_S328_weg_der_staerke.cpp) dieselben je Ton (Ende der Zeile einer Liste:
  drive spread vena inside strips edge shape lowpass), dazu `drive=` und `inside=` an `table`, `reach` und `polish`.
- Der neue Zustand heißt in allen Aufrufen `drive=1 inside=0.145`.
- Die Rastersuche in [`…_weg_suche.py`](proben/2027-01-01_S328_weg_suche.py) sucht das Pegelziel jetzt bis −8 dB.
- Die Messung der UNSW und die Tabelle der TU Berlin liegen nur lokal (keine Lizenz, CC BY-NC-SA); ihre Werte stehen hier nur als Abstand zum Modell.
- Gebaut mit [diesem Skript](proben/2027-01-01_S327_strahl_bau.bat). Auswerter und gefundene Wege: `.claude/handover/s329/`.
