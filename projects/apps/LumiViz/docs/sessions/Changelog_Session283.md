# Changelog Session 283 (2026-12-17)

> Atmung und Lippe am Blech werden sichtbar: im Instrument-Editor stehen Lunge, Atemzeichen und der Vorrat über der Zeit,
> und das Alphorn-Demo und der Kühreihen gibt es in einer Fassung, in der der Spieler atmet.

## Neu

- **Alphorn-Demo und Kühreihen mit Atmung und Lippe:** `alphorn_breath_demo` und `full/kuehreihen_appenzeller_breath_demo`
  — *Lungs* an (4 l), Atemzeichen aus *Breathe from notes* (Alphorn 6, Kühreihen 15), *Spread* an; keine Note wird leer.
  Die bisherigen Fassungen bleiben zum Vergleich.
- **Zeile Breath** im Instrument-Editor (Posaune, Trompete, Alphorn): *Lungs*, Vorrat in Litern, *Spread*,
  *Breathe from notes...* (rechnet im Hintergrund, ein Schritt für Undo) und eine Summe „Lungs 4.0 l · used … · … empty“,
  rot, sobald die Lunge irgendwo leer wird.
- **Spur der Atemzeichen** direkt über den Noten: ein Komma mit seiner Dauer; Klick legt an, Ziehen verschiebt,
  Doppelklick setzt die Dauer, Rechtsklick löscht. Der Teil einer Note, den ein Zeichen abschneidet, ist gestrichelt.
- **Spur Lungs** ganz unten: der Vorrat über der Zeit, rot, wo er leer ist; die Note, an der das geschieht, ist rot und ihr
  stummer Rest gestrichelt. Der Tooltip nennt Vorrat und Fluss.
- Handbuch 1.209.0 dazu, mit den Dateifeldern `breaths`, `lungs`, `spread`.

## Geändert

- Die Abdrücke der Blech-Instrumente und -Loops in der Klangfassung nachgeführt (seit S282 veraltet, die Werte sind gleich).

## Bekannt

- Atemzeichen und Lungenspur rechnen mit dem Tempo des Loops; eine Tempo-Spur verschiebt sie im Editor nicht.

## Offen / Plan für die nächste Session

- **Schub:** mehr Luft je Zeit über die geschriebene Dynamik (*breath* über 1, höchstens ff) ist entschieden; wie er wirkt,
  ist noch zu entscheiden — als Produkt wirkte er an leisen Noten nicht (SB1-1).
- **Einatmen als Rampe:** ein Atemzeichen bekommt eine Menge, die Lunge füllt sich über seine Dauer (EA1).
- Danach die ganzen Stücke mit Atemzeichen und *Lungs* und der Abschluss von Schritt 34m-10f.
