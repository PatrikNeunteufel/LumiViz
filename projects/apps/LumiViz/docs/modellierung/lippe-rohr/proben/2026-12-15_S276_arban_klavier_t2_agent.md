> **Bericht eines Agenten (S276, AR1 a), unverändert.** Klavier des Arban, *Fantaisie brillante*, PDF-Seiten 4–5; die Taktnummern des Berichts beginnen bei 201 und sind in `asset/loop/arban_fantaisie_brillante.py` die Takte 38–71 (Takt − 163). Die Daten wurden geprüft wie im Kopf des Moduls beschrieben.

# Bericht t2 — Klavier, PDF-Seiten 04 und 05, Takte 201–234

Kopferkennung: `koepfe.py` meldete auf Seite 4 nur 2, auf Seite 5 nur 3 Systeme, auch mit `KOEPFE_TEIL=25`.
Ich habe deshalb nur an der Lupe gelesen: mit einem eigenen Raster (`raster.py`, Tonnamen auf Linien und
Zwischenräumen) und einem Säulenmaß (`saeule.py`, Kopfmitte in Stufen gegen die Linien). Bei Köpfen unter dem
System setzt dieser Stich Köpfe und Hilfslinien etwa eine halbe Stufe zu tief. Ich habe die Lage deshalb an den
Hilfslinien bestimmt: Ein Kopf unter der c¹-Hilfslinie, ohne Linie durch den Kopf, ist B3.

## Takte je Seite und System

| Seite | Sys. | Takte | Schlüssel rh / lh | Vorzeichnung | Bemerkung |
|---|---|---|---|---|---|
| 4 | 1 | 201–204 | G / F | 2 ♭ | nach 203 Doppelstrich; Klavier ohne neue Vorzeichnung (nur das Cornet wechselt) |
| 4 | 2 | 205–208 | G / F | 2 ♭ | viele Versetzungszeichen (Des, Ges) |
| 4 | 3 | 209–210 | G / F | 2 ♭ | 210 Kadenz: Halbe mit Fermate + halbe Pause mit Fermate = 16 |
| 4 | 4 | 211–214 | G / F | 2 ♭ | 8a ab 211 Schritt 10 |
| 5 | 1 | 215–218 | G / F | 2 ♭ | 8a durchgehend, endet mit 218 |
| 5 | 2 | 219–223 | G / F | rh 2 ♭, **lh ohne gedruckte Vorzeichnung** | 221 = 12 lang, 222 = 4 (Viertelpause, zwischen Doppelstrichen), 223 Segno, p, Thema |
| 5 | 3 | 224–228 | G / F | 2 ♭ | |
| 5 | 4 | 229–234 | G / F | 2 ♭ | 230 = 12 lang, darüber FIN.; 231 = 4 (Viertelpause), Doppelstrich; 232–234 Teil B |

`LAENGE = {221: 12, 222: 4, 230: 12, 231: 4}`

## Unsichere Stellen

1. Takt 212, rh: Nach dem Punkt der Viertel F steht ein Fleck in Kopfform auf der Höhe von A4. Ich habe ihn nicht
   gezählt, weil der Takt sonst nicht aufgeht. Takt 216 hat dieselbe Figur als Viertel mit gebundener Achtel.
2. Takt 214, rh: Den Bogen von der Viertel C zur ersten Sechzehntel C habe ich als Haltebogen gelesen (C6 = 5).
   Ist es ein Bindebogen, wird daraus C6 4 + C6 1.
3. Takt 229, rh, zweites Viertel: Die untere Note steht tiefer als im ersten Viertel. Gelesen als A3 (A3/D4), möglich
   ist auch B3 (wie im ersten Viertel).
4. Takte 219–223, lh: Im Bass-System von Seite 5, System 2 ist keine Vorzeichnung gedruckt (wohl vergessen). Das
   betrifft nur Takt 223: Den Bass habe ich als B1/B2 nach der Tonart gelesen.
5. Mittelstimme der Begleitakkorde in den Takten 201, 211–213 und 215–217 (lh F3–B3–Es4): Das Säulenmaß lag bei
   9,0–9,8 Stufen (B3 = 9, C4 = 10). An der Lupe steht der Kopf aber unter der Hilfslinie, im Zwischenraum über der
   A3-Linie, also B3. Die Akkorde in Takt 202 (zweite Hälfte) und 214 haben dagegen klar A3 und C4 (F-Dur bzw. F7).
6. Takt 203, 206, 207, 230: Akkorde der rechten Hand unter dem System und F3 im Bass-System hängen am selben Hals.
   Das F3 habe ich der lh zugeteilt.

## Ausführung

- 8a in rh ausgeführt: Takt 211 ab Schritt 10 bis Takt 218 einschließlich (in `anm` vermerkt).
- Dynamik: 219 und 220 ff (unter der rh, Schritt 4), 223 p. Die Kadenz 210 trägt ff nur im Cornet.
- Fermaten: 210 (rh und lh), 221 (Achtelpause), 229 (Halbe rh und lh).

## Prüfer

```
gut: Takte 201-234
```
