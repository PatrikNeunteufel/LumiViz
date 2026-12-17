# Changelog Session 282 (2026-12-17)

> Zwei Spieler statt einem: spielen zwei Kanäle dasselbe Blech-Muster, kann jeder Ton jetzt ein wenig anders intoniert
> sein — so weit, wie Trompeter es nach der Messung von Bertsch 1998 tun.

## Neu

- **Spread** an Instrument-Mustern (Vorgabe aus): an Posaune, Trompete und Alphorn bekommt jedes Vorkommen einer Note einen
  festen Versatz der Lippe. Wie weit die gespielte Tonhöhe dabei streut, folgt dem Teilton der Taste (Teilton 2 rund
  14 Cent, darüber 7–10 Cent; Bertsch 1998). Dasselbe Muster auf zwei Kanälen klingt so wie zwei Spieler. In der Datei
  `spread`; im Editor zu sehen kommt mit dem nächsten Schritt.
- Die drei Blech-Instrumente kennen den Grundton ihres offenen Rohrs, die Streuung je Teilton und je Taste, wie stark die
  Lippe den Ton zieht. Am Klang ändert sich ohne *Spread* nichts.
- Messung unter `docs/modellierung/lippe-rohr/proben/2026-12-17_S282_streuung_messung.md`.

## Geändert

- Posaune, Trompete, Alphorn neu gestimmt (nur die neuen Werte, der Klang ist gleich).

## Bekannt

- An wenigen Tasten zieht die Lippe des Modells den Ton kaum (Trompete 59 / 60, Alphorn 58 / 61 / 68) oder gegenläufig
  (Alphorn 64 / 66), im ff der Trompete springt er an 63 / 66 / 72 — dort streut der Ton weniger bzw. mehr als gemessen.
  Wird mit dem Schritt zur Biegung der Lippe geprüft.

## Offen / Plan für die nächste Session

- Atemzeichen, Lunge, *Spread* und der Befehl *Breathe from notes* im Instrument-Editor nach der Skizze, Handbuch, ganze
  Stücke mit Atemzeichen.
- Die Linie *lip* biegt weniger, als gemessen ist (Befund S281) — eigener Schritt danach.
