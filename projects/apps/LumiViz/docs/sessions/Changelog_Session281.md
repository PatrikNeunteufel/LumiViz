# Changelog Session 281 (2026-12-17)

> Das Blech atmet: Posaune, Trompete und Alphorn kennen jetzt ihren gemessenen Luftverbrauch, ein Muster kann
> Atemzeichen tragen und eine Lunge, die leer werden kann — und ein Befehl setzt die Atemzeichen aus den Noten.

## Neu

- **Atemzeichen** an Instrument-Mustern: ein Zeichen kürzt die Note davor um seine Dauer (Vorgabe 0,3 s) und lässt den
  Spieler einatmen; die Note selbst bleibt. In der Datei `breaths` (`.lvloop` Fassung 22). Im Editor zu sehen kommt mit
  dem nächsten Schritt.
- **Lunge** am Muster (*Lungs*, Vorgabe aus): an Posaune, Trompete und Alphorn sinkt der Vorrat (Vorgabe 4 l) mit dem
  Luftverbrauch jeder Note, eine Pause ab 0,3 s oder ein Atemzeichen füllt ihn, ist er leer, endet der Ton. Der
  Luftverbrauch folgt der gemessenen Dynamik (Trompete nach Fréour u. a. 2010, Posaune nach Fréour 2013, Alphorn wie die
  Posaune). In der Datei `lungs`.
- **Breathe from notes** (in der Planung; der Befehl im Editor folgt): setzt Atemzeichen an Pausen und dort in Phrasen,
  wo der Vorrat nicht reicht — nach der längsten Note in der zweiten Hälfte des Vorrats. In Arban, Guilmant und
  Kühreihen wird danach kein Ton mehr leer.
- **Recherche** zu Fluss, Lungenvolumen und Atemstellen am Blech unter `docs/modellierung/lippe-rohr/recherche/`.

## Geändert

- Posaune, Trompete, Alphorn tragen das Flussgesetz `airFlow` und die gespielte Dynamik `dynamicLevels` je Taste — am
  Klang ändert sich nichts.
- Arban, Guilmant und Kühreihen tragen den Maßstab ihrer Dynamik (0,5) für die Lunge; die Lunge ist aus, sie klingen wie
  vorher.
- `kuehreihen_appenzeller_demo2`: die 15 Posaunennoten über dem Umfang (77, 78) liegen eine Oktave tiefer und klingen.

## Offen / Plan für die nächste Session

- Streuung der Lippe je Vorkommen nach dem Teilton (zwei Kanäle mit demselben Muster werden zwei Spieler).
- Atemzeichen, Lunge und Befehl im Instrument-Editor nach der Skizze, Handbuch, ganze Stücke mit Atemzeichen.
- Die Linie *lip* biegt weniger, als gemessen ist (Befund S281) — eigener Schritt danach.
