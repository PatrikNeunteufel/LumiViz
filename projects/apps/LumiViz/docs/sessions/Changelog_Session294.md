# Changelog Session 294 (2026-12-20)

> Am Programm ändert sich nichts. Für das Binden von Tönen am Blech — Legato, Lippenbindung, Glissando — liegt die Herleitung vor:
> Der Rechenkern kann den Wechsel im laufenden Ton schon, es fehlen der Blasdruck der zweiten Note, eine Zeit für Ventile und Zug
> und der Weg von der Note im Editor bis zum Kern. Entschieden ist, wie gebunden wird: *Legato* ohne Zunge, *Soft tongue* als neue
> Angabe an der Note, *Slide* als Glissando.

## Neu

- Herleitung `docs/modellierung/lippe-rohr/2026-12-20_S294_herleitung_bindung.md` mit Teilplan 34m-10h-1 bis -6 und Schwellen für
  den Bau.
- Probe am Kern `lipReed`: `proben/2026-12-20_S294_bindung_probe.cpp` (zwei gebundene Noten, Lippe, Blasdruck, Zug und Ventile je
  für sich über die Zeit geführt), Auswertung `…_bindung_auswertung.py` und `…_bindung_arten.py`, Protokoll
  `…_bindung_messung.md`, je Lauf `…_bindung_laeufe_<runde>.md`.
- Recherche `recherche/2026-12-20_S294_bindung_zug_zunge_ventil_agent.md` (Zug der Posaune, Legato-Zunge, Ventilbindung).
- Zwei Quellen unter `quellen\lippe-rohr`: Kemp u. a. 2015 (Zug der Posaune), Ekdahl 2001 (Bewegung des Zugs im Spiel).

## Geändert

- Konzept 0.181.0: LL1 a (die Zahl der Linie *lip* bleibt Cent der Lippe), LL2 a (hohe Teiltöne gegen die Analyse bis 1,4 dB an
  Posaune und Trompete, 0,6 dB am Alphorn); 34m-10h hergeleitet.
- Bericht `2026-12-20_S293_rechenfassung4.md` §8 und Stand: LL1 a, LL2 a entschieden.
- Offene Punkte 1.547.0, Index der Quellen.

## Befund

- Mit der Lippe aus 34m-10g wechselt eine Kette aus zwei Noten an Posaune, Trompete und Alphorn ohne falschen Ton und ohne
  Abriss (87 Paare, drei Stärken), solange die Lippe springt. Gleitet sie langsam, reißt der Ton in der Tiefe ab.
- Der Kern bläst die ganze Kette mit dem Druck der ersten Note; aufwärts im Leisen stirbt der Ton der zweiten.
- Ventile, die springen, knacken; der Zug des Kerns ist rund fünfmal schneller als eine Hand.
- Die Lippenbindung dauert aufwärts so lange wie am Horn gemessen (Quarte 48–74 ms, Oktave 56–80 ms); abwärts geht das Modell
  schneller als die Spieler.
- Glissando über den Zug gelingt ohne Mulde. Lippenglissando geht an der Trompete und am Alphorn aufwärts; in der Tiefe reißt es ab.

## Entschieden

- BH1 a: *Legato* bindet ohne Zunge; *Soft tongue* wird eine dritte Angabe an der Note; die Posaune stößt im *Legato* von selbst leicht
  an, wo ihr Zug läuft.
- BH2 a: die Lippe springt beim Wechsel in beiden Richtungen.
- BH3 a: *Slide* ist an Trompete und Alphorn das Lippenglissando, an der Posaune das Glissando über den Zug.

## Offen

- Der Bau (34m-10h-1 bis -6), danach 34m-11.
