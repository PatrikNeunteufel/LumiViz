# Changelog Session 290 (2026-12-18)

> Der Blasdruck der Blechblasinstrumente für Pianissimo und Fortissimo ist mit der Lippe mit zwei Schwingungen
> nachgerechnet und bleibt, wie er ist. Dabei hat sich gezeigt, dass diese Lippe zu wenig Luft durchlässt und die
> Posaune über ihren Umfang zu ungleich laut macht; das wird vor dem Bau in einem eigenen Schritt geklärt. Am Klang
> ändert sich noch nichts.

## Neu

- Herleitung des Blasdrucks unter `docs/modellierung/lippe-rohr/2026-12-18_S290_herleitung_blasdruck.md`.
- Messfall `LUMIVIZ_34M10G2C_MESSUNG` in den Unit-Tests: je Taste die Kennlinie über dem Blasdruck (Pegel, Tonhöhe,
  Einschwingen, Luftfluss, Helligkeit), die Dynamik am gehaltenen Ton und die Lautheit über den Umfang.
- Auswerter `docs/modellierung/lippe-rohr/proben/2026-12-18_S290_blasdruck_auswertung.py` mit 13 Messläufen
  (`proben/2026-12-18_S290_blasdruck_messfall_*.md`) und seinem Bericht.
- Neue Vergleichsgrößen aus vorhandenen Quellen: gemessener Blasdruck und Luftfluss von leise nach laut (Fréour 2013,
  Fréour u. a. 2010) und der Pegel je Ton im Pianissimo und Fortissimo (Aufnahmen der TU Berlin).

## Entschieden

- **BF1 a:** der Blasdruck bleibt beim 1,25-Fachen der Schwelle im Pianissimo und beim 3,4-Fachen im Fortissimo; drei
  Messungen an Spielern bestätigen diese Werte.
- **BF2 a:** der Blasdruck endet an allen drei Instrumenten bei 25 kPa, dem höchsten am Menschen gemessenen Wert; eine
  Taste wird ausgeliefert, wenn sie im Pianissimo darunter spielt. Am Alphorn sind das nach heutigem Stand die
  Naturtöne 2 bis 18.
- **BF3 a:** neuer Teilschritt 34m-10g-2e vor dem Stimmer — warum die Lippe mit zwei Schwingungen wenig Luft
  durchlässt und im Fortissimo dunkel bleibt, und wie sich das beheben lässt.

## Befund

- Mit zwei Schwingungen ist die Posaune über ihren Umfang 33 LU ungleich laut (Grenze 22; mit einer Schwingung 16),
  ihre Dynamik am gehaltenen Ton 10 dB (mit einer Schwingung 15; gemessen 32), der Luftfluss im Fortissimo in der
  tiefen Lage ein Fünftel des gemessenen.
- Weder ein anderer Blasdruck noch die geprüften Lippenwerte (Ruhespalt, Breite, zweite Schwingung ohne statischen
  Anteil) beheben das.

## Geändert

- Konzept 0.177.0, Offene Punkte 1.542.0.

## Offen / Plan für die nächste Session

- 34m-10g-2e (Fluss und Helligkeit der Lippe mit zwei Schwingungen), danach der Stimmer (2d) und die Instrumente
  (34m-10g-3).
- Testing-MSVC baut weiter nicht.
