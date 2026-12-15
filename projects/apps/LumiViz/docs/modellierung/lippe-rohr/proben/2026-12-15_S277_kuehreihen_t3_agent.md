> **Bericht eines Agenten (S277, KH2 a), unverändert.** Gitarre und Klavier des *Kühreihens der Appenzeller* Nr. 9, PDF-Seiten 31–32; die Takte heißen hier `S<Seite>-<System>-<Takt im System>`, in `asset/loop/kuehreihen_appenzeller.py` steht derselbe Schlüssel im Feld `quelle`. Die Daten wurden geprüft wie im Kopf des Moduls beschrieben.

# t3: PDF-Seiten 31 und 32 (Druckseiten 17 und 18) — Gitarre und Klavier

Gelesen an 300-dpi-Bildern (`pdftoppm -r 300`), jeder Takt an Lupen von 2- bis 5-facher Vergrößerung
(Zeilen und Hilfslinien je Kopf abgezählt). Ohne automatische Kopferkennung. Singstimme nur zum Gegenhören benutzt.

## Geteilte Takte (Anweisung LumiViz)

Zwei Takte laufen ohne Taktstrich über einen Zeilenumbruch. Jeder steht als **ein** Takt unter dem Schlüssel des
Systems, in dem er beginnt; das nächste System zählt ab dem ersten Taktstrich mit n = 1:

- `S31-1-5` (2/4, laenge 8): Schritte 0–3 am Ende von System 1, Schritte 4–7 am Anfang von System 2.
- `S31-2-7` (12/8, laenge 24): Schritte 0–11 am Ende von System 2, Schritte 12–23 am Anfang von System 3.

## Systeme

| Seite | System | Takte | Taktart | Besonderheiten |
|---|---|---|---|---|
| 31 | 1 | 5 | 2/4 | `-5` läuft in System 2 weiter |
| 31 | 2 | 7 | 2/4, ab `-7` 12/8 | Doppelstrich und 12/8 vor `-7`; `-7` läuft in System 3 weiter |
| 31 | 3 | 4 | 12/8 (`-1`), dann 2/4 | Fermaten in `-1`; Doppelstrich und 2/4 vor `-2` |
| 32 | 1 | 10 | 2/4 | |
| 32 | 2 | 5 | 2/4 (`-1`), dann C | Fermate in `-1`; Doppelstrich und C vor `-2`; Wiederholungszeichen in `-4`, `-5` |
| 32 | 3 | 4 | C (`-1`, `-2`), dann 12/8 | Fermaten in `-2`; Doppelstrich und 12/8 vor `-3`; Schlussstrich nach `-4` |

Seite 31: 16 Takte, Seite 32: 19 Takte, zusammen 35.

## Ausgeschrieben

- **Gitarren-Tremolo:** zwei Halbe (Bass und Akkord, hohle Köpfe) durch einen Balken verbunden — als Achtel im Wechsel
  Bass, Akkord, Bass, Akkord ausgeschrieben: `S31-1-2`, `S31-1-3`, `S31-2-1`, `S32-1-6` bis `S32-1-9`.
- **Wiederholungszeichen ∕.** (halber Takt) in der Gitarre `S32-2-4`, `S32-2-5`: die erste Takthälfte (Bass + drei
  Akkorde) wiederholt.
- **RH punktierte Viertel mit Schrägstrich durch den Hals** (`S32-2-4` zweite Hälfte, `S32-2-5`, `S32-3-1`): als drei
  gleiche Achtel ausgeschrieben. Der Strich sitzt wie ein flacher Kopf auf der obersten Linie; ich lese ihn als
  Tremolostrich, nicht als Kopf (F#5 / G5 würde zur Gitarre an der Stelle nicht passen, und die Gruppe davor besteht
  aus drei Achteln Pause + Akkord, wie die Gitarre).

## Unsichere Lesarten

1. `S32-2-4`, `S32-2-5`, `S32-3-1` RH: Schrägstrich als Tremolo (3 Achtel) gelesen — möglich wäre eine echte
   punktierte Viertel (Akkord gehalten) mit einem Zusatzkopf F#5 bzw. G5. Klanglich: drei Achtel ↔ eine gehaltene
   punktierte Viertel.
2. `S31-2-1` RH erster Akkord A4/C5 gegen D-Dur der Gitarre (A4/D5/F#5) — zweimal an der Lupe geprüft, bleibt C5
   (Durchgang zu D7).
3. `S32-3-2` RH Schritt 4: D5 und D4 an einem Hals gelesen (Oktave); möglich wäre D4 als zweite Stimme (`rh2`) —
   gleiche Dauer, klingt gleich.
4. `S32-3-3` RH zweite Gruppe E4/C5 (nicht G4/E5 wie an der entsprechenden Stelle `S31-2-7`); dritte und vierte Gruppe
   mit D4 unten. An der Lupe so gelesen; die Seite 31 und Seite 32 setzen die Klavierstimme hier verschieden.
5. `S32-3-4` RH Schlussakkord D4/G4/B4 (der unterste Kopf knapp unter der E4-Linie, D4 statt E4).
6. Köpfe von Akkorden in Terzabstand liegen im Druck oft etwas höher als die Linie; Lage je Paar über den Abstand der
   beiden Köpfe entschieden (z. B. LH G3/B3 in `S31-1-1`, `S31-1-4`).
7. Die zweite Achtel-Gruppe der Gitarre in `S31-2-7` / `S32-3-4` beginnt mit einzelnem G4 (kein Bass G3) — so gedruckt.

## Vorzeichen

F natural in `S31-3-1` (Gitarre und RH, je F5 mit Auflösungszeichen, gilt bis Taktende). C#5 mit Kreuz in der Gitarre
`S31-3-2` bis `S31-3-4` und `S32-1-1`. Sonst nur die Vorzeichnung Fis.

## Fermaten

`S31-3-1`: Gitarre Schritt 22, RH Schritt 22, LH Schritt 18. `S32-2-1`: alle drei Zeilen Schritt 0. `S32-3-2`: alle
drei Zeilen Schritt 8. `S32-3-4`: Gitarre Schritt 22 (Achtel), RH und LH Schritt 18.

## Prüfung

`pruefe()` läuft sauber: 35 Takte, 0 Fehler. Haltebögen kommen auf diesen Seiten nicht vor. Gegenhören mit der
Singstimme: alle Akkorde liegen auf G, D/D7, C, A7 (über D, `S31-3-2…`, `S32-1-1`) und G7 (`S31-3-1`).
