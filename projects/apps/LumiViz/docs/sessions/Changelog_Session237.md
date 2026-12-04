# Changelog Session 237 (2026-12-04)

> Diese Sitzung hat geklärt, warum nach einem glatten Slide die Teiltöne neben der exakten Saite lagen (GW4 a), und den Fehler
> behoben. Er saß nicht im Slide, sondern im Nachführen des Umlauffilters, und traf auch Bend und Vibrato aus 34k-8c. Damit ist
> 34k-8d-4 erledigt.

## Entschieden

- **GW5 a:** an Saiten mit wechselnder Lage rechnen Verlust, Kette und Glied in Direktform I; das Glied steht vorn und liest
  seine Eingänge im Ring.
- **GW6 a:** der Verlust je Slide hält bei 5 ms je Halbton −2 dB auf 0,35 dB (im Mittel über die Phase), ab 20 ms auf 0,05 dB.
- **GW7 a:** glatter Slide Grundton ≤ 0,1 dB und Teiltöne 2–6 ≤ 1,2 dB neben 20 lg(L0 / L1); Bend hin und zurück gegen die
  gehaltene Note Band und Grundton ≤ 0,1 dB, Teiltöne 2–6 ≤ 1,0 dB; Vibrato im Band ≤ 0,15 dB.

## Befunde

- **Ursache (GW4 a):** das Umlauffilter stand in transponierter Direktform II und behielt beim Umstimmen (je 24 Takte) seinen
  Zustand. Der passt nicht zu den neuen Beiwerten; je Umstimmen entsteht ein Stoß, der sich im Ring aufsummiert.
- Am Kern vor der Reparatur, gegen die gehaltene Note derselben Lage (Soll 0 dB): Bend 100 / 200 / 400 Cent hin und zurück im
  Band +0,35 / +1,40 / +2,18 dB, Teiltöne 2–6 bis 13 dB; Vibrato 30 Cent über 0,6 s im Band +6,10 dB.
- Die Messung je Teilton (`teiltonAuf`) trägt: an der exakten Saite Frequenzen auf 0,001 Hz, die vier Stücke auf 0,1 dB gleich.
- Das Abbild des Rings in der Probe S236 trug einen Vorzeichenfehler (−rueck statt +rueck im Ring). Ihre Zahlen im Band gelten,
  ihre Zahlen je Teilton für den Ring nicht.
- An Teiltönen 37–46 dB unter dem Grundton weicht schon die exakte Saite der Probe um bis 2,2 dB von 20 lg(L0 / L1) ab; ob das
  die Saite ist oder die Rechnung der Probe, ist nicht geklärt.

## Neu

- `umlauf::IirSignal` (Direktform I) und `Umlauflauf(filter, amRing)` mit `schrittAmRing`; `InstrumentModels` 0.28.0.
- Probe `docs/modellierung/gezupfte-saite/proben/2026-12-04_S237_slide_je_teilton.py` mit Ergebnisdatei: die exakte Saite gegen
  fünf Abbilder des Rings, je Teilton.
- Neuer Fall „34k-8d-4 Nachfuehren: Bend hin und zurueck und Vibrato gegen die gehaltene Note“.

## Geändert

- Ketten mit Legato, Slide, Bend oder Vibrato klingen anders als vorher; Saiten ohne wechselnde Lage sind Bit für Bit gleich.
- Nach der Reparatur am Kern: Bend hin und zurück im Band ≤ 0,06 dB, Grundton ≤ 0,03 dB, Teiltöne 2–6 ≤ 0,73 dB; Vibrato im
  Band −0,08 dB; glatter Slide Grundton ≤ 0,05 dB, Teiltöne 2–6 ≤ 0,95 dB.
- Der Verlust je Slide liegt bei 5 ms je Halbton jetzt bei −1,70 … −2,20 dB (vorher −1,84 … −2,17 dB, mit dem Pumpen darin),
  ab 20 ms unverändert −2,00 … −2,04 dB.
- Der Fall „34k-8d-4 Slide“ prüft das glatte Gleiten je Teilton, statt es nur zu melden.
- Konzept 0.127.0, Herleitung der gezupften Saite 1.20.0 (§10a), Offene Punkte 1.467.0, Modul-Doku `InstrumentModels` 0.28.0.

## Tests

- Enger Filter unter Release-clang 166 / 166 und unter Testing-MSVC 166 / 166, beide nach Neukonfigurieren; kein voller Lauf,
  keine Rechenzeit; 1979 Cases.
