> **Bericht eines Agenten (S276, AR1 a), unverändert.** Klavier des Arban, *Fantaisie brillante*, PDF-Seiten 8–10; die Taktnummern des Berichts beginnen bei 401 und sind in `asset/loop/arban_fantaisie_brillante.py` die Takte 109–162 (Takt − 292). Die Daten wurden geprüft wie im Kopf des Moduls beschrieben.

# Bericht t4: Klavier, PDF-Seiten 08–10, Takte 401–454

Vorzeichnung in allen Systemen 2 ♭, Takt C. Schlüssel: rechte Hand G, linke Hand F. In keinem System wechselt ein Schlüssel.

Werkzeug: `koepfe.py` fand auf S. 8 nur 2 und auf S. 9 nur 3 Systeme (`KOEPFE_TEIL=25` ergab dasselbe), die Systemzuordnung
war unbrauchbar. Gelesen habe ich deshalb an eigenen Lupen mit eingezeichneten Linien (`n.py`). Unsichere Köpfe habe ich mit
einem senkrechten Pixelprofil (`prof.py`) gegen die gemessenen Notenlinien entschieden.

## Takte je Seite und System

| Seite | System | Takte | Inhalt |
|---|---|---|---|
| 8 | 1 | 401–404 | Schluss des Tutti (8a bis 403), 404 = 12 Sechzehntel, Doppelstrich |
| 8 | 2 | 405–409 | 405 Auftakt (4), dann 2. Variation, 𝄋 vor 406 |
| 8 | 3 | 410–414 | 412 mit Fermate, 413 = 12 mit FIN und Doppelstrich, 414 Auftakt (4) |
| 8 | 4 | 415–418 | Teil B, 418 rall. |
| 9 | 1 | 419–422 | Tempo, 422 rall., D.C. |
| 9 | 2 | 423–427 | 423 Auftakt TUTTI (4), 424–427 mit 8a |
| 9 | 3 | 428–431 | Tutti wie 401–404 (8a bis 430), 431 = 12, Doppelstrich |
| 9 | 4 | 432–436 | 432 Auftakt (4), 3. Variation, 𝄋 vor 433 |
| 10 | 1 | 437–440 | Doppelstrich nach 439, 440 al Coda = 12 |
| 10 | 2 | 441–445 | 441 Auftakt (4), Teil B der 3. Variation, 444 ff |
| 10 | 3 | 446–449 | 449 D.C. |
| 10 | 4 | 450–454 | CODA, Triolen in 452/453, 454 Schlussakkord mit Fermate |

Kurze Takte stehen in `LAENGE`: 404, 413, 431 und 440 mit 12 Sechzehnteln; 405, 414, 423, 432 und 441 mit 4.

## Unsichere Stellen

1. 402 und 429, linke Hand, Schlag 3: oberer Ton C4 oder D4. Das Profil lag zwischen beiden, gewählt wurde C4 (ii6).
2. 402 und 429, linke Hand, Schlag 4: Bb3 oder C4, gewählt wurde Bb3. In 425 an derselben Stelle ist es klar C4.
3. 423, rechte Hand: der dritte Auftaktton F5, möglich ist G5.
4. 436, rechte Hand: der Akkord Eb5 F5 A5 C6 (hohle Köpfe, zickzack gesetzt). Ob Eb5 dabei ist, ist nicht sicher.
5. 438, rechte Hand:
   - Schlag 2: D6, möglich ist C6.
   - zweites Achtel der Achtelgruppe: A5, möglich ist Bb5.
   - Wellenlinie unter dem letzten Achtel: Triller oder Tremolo, unklar.
6. 439, rechte Hand: Eb6 auf Schlag 2½, möglich ist D6. A5 auf Schlag 4, möglich ist Bb5.
7. 444, rechte Hand: A5 im fünften Achtel, möglich ist Bb5.
8. 445, rechte Hand: das letzte Achtel als Eb6. Ohne Vorzeichen; E6 oder D6 sind möglich.
9. 446, rechte Hand:
   - 2. Achtel: D6, möglich ist Eb6.
   - 3. Achtel: C#6, folgt der Vorzeichenregel, kein ♮ sichtbar.
   - 6. Achtel: Eb5, laut Vorzeichnung. Musikalisch wäre E5 möglich.
10. 446, linke Hand: die zweite Bassnote A2 ist hohl gedruckt und wurde als Viertel gelesen.
11. 449, rechte Hand: der Rhythmus auf Schlag 2 (E5-Viertel über C5–Bb4-Achteln; Bb4 hohl gedruckt).
12. 449, rechte Hand: das letzte Achtel E5. Es folgt dem ♮ aus Schlag 2; musikalisch wäre Eb5 möglich (wie im Auftakt 432).
13. 451, rechte Hand: die Akkorde 2–4. Zwischen F-Dur und F7 nicht sicher zu trennen.
14. 452 und 453, rechte Hand: einzelne Akkorde könnten F7 statt B-Dur sein. Gelesen wurde überwiegend B-Dur, in 453 der dritte
    Triolenakkord als F7.
15. 454, linke Hand: Oktave Bb1/Bb2; möglich ist nur Bb2.
16. 437 und 447: die Akkorde wurden nur am Bild mit 433 bzw. dem Muster verglichen, nicht einzeln gemessen.
17. 409, 415, 417: der Bass ist als einfaches F2 gelesen. In 412 steht auf Schlag 1 die Oktave F2/F3.

## Ausgabe des Prüfers

```
gut: Takte 401-454
```
