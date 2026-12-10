# Changelog Session 260 (2026-12-10)

> Die Oud reicht jetzt bis E5, wie Virtuosen sie bis an die Rosette spielen. Die *Touchiat Remel Maïa* spielt als
> ganzes Stück auf der Oud mit Conga und Bongo. Die Rags tragen ihr Tempo nach Joplins Rolle.

## Neu

- Beispiel `full/touchiat_remel_maia_demo` (*Touchiat Remel Maïa*, Yafil / Rouanet Nr. 23) auf `oud`: 221 Takte eine
  Oktave unter der Notation, der Begleitrhythmus der Ausgabe auf Conga (tief) und Bongo (hoch), ♪ = 160.
- Beispiel `classical_guitar_melody_demo`: der Nuancen-Loop der Gitarre mit einer Melodie über den gehaltenen Tönen.
- Die Daten von *Maple Leaf Rag* und *The Entertainer* tragen ihr Tempo (♩ = 122 und 106), der Maple Leaf dazu das
  gemessene Tempo je Teil für die spätere Tempo-Spur.

## Geändert

- Die Oud hat 16 Bünde statt 12 und reicht bis E5; Stimmung und Klangfilter sind für den ganzen Umfang neu gerechnet.
- Die Oud ist auf den gemeinsamen Pegel neu eingestellt; ihre Loops klingen dadurch rund 2,6 dB leiser.
- Ganze Stücke auf der Oud spielen mit einer eigenen Tafel der Stärken, nach der gemessenen Lautheit einer Gitarre.
- Bibliothek `InstrumentModels` 0.37.0.

## Befunde

- An einer Gitarre liegen ff, mf und pp im Median 5,2 und 9,1 LU auseinander (Iowa MIS, 111–115 Tonpaare).
- Das Modell der Oud gibt je dB Anschlagstufe nur 0,74 LU, weil ein leiser Anschlag die tiefen Teiltöne hebt.
