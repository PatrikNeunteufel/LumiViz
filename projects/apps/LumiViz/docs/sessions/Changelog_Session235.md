# Changelog Session 235 (2026-12-03)

> Diese Sitzung hat die Artikulationen der gezupften Saite in den Kern gebaut, die ersten drei Schritte von 34k-8d: Palm mute,
> Flageolett und die linke Hand (Tapping, Hammer-on, Pull-off). Slide, Up / Down und der Abschluss von 8d stehen aus.

## Entschieden

- **Teilplan 34k-8d:** sechs Schritte, die zwei Kipppunkte zuerst (Konzept §6).
- **ZG9 a:** die Saitenlage ist ein eigener Wert in der Gruppe *Articulation*, nicht Teil des Saitensatzes.
- **ZG10 a:** bei Palm mute liegt die Hand auf allen Saiten des Satzes, auch auf den mitschwingenden.
- **ZG11 a:** Hammer-on und Tapping am Kern angepasst (5,3 m/s); der Pull-off bleibt bei 1,7 mm.

## Neu

- **Palm mute:** die Saite trägt nahe am Steg Punkte, an denen die Hand die Welle teils zurückwirft und dämpft.
- **Flageolett:** der Kern regt nur die Teiltöne mit Knoten am Finger an und gibt den Rest des Zupfs, der an der Saite mit Finger
  rasch abklingt, für 0,2 s am Steg dazu (neue Datei `zupf/Flageolett`).
- **Linke Hand:** Tapping und Hammer-on schlagen das Saitenende um die Saitenlage auf den Bund; ein Pull-off zupft am alten Bund;
  wird die Saite länger, ruht das neue Stück.
- Werte in *Articulation*: Palm mute, Auflage der Hand, *Touch*, Kuppe, Saitenlage je Saite, Tempo von Hammer-on und Tapping,
  Tiefe und Winkel des Pull-off — mit Quelle.
- Bezug `docs/modellierung/gezupfte-saite/proben/2026-12-03_S235_bezug_artikulationen.py` und acht neue Fälle.

## Geändert

- Konzept 0.125.0, Herleitung der gezupften Saite 1.18.0 (§10a: was gebaut ist), Offene Punkte 1.465.0.

## Befunde

- Die Punkte im Ring bleiben mit dem Durchgriff am Steg passiv (180 Noten, Mute bis 2).
- Ein Flageolett braucht 11–25 ms mehr Aufbau je Note — unter der Grenze von 30 ms aus ZG5 a.
- Am Kern trägt schon das ruhende neue Stück den Sprung nach einem Pull-off (+3,6 dB ohne Zupf); der Hammer-on reagiert nur
  schwach auf das Tempo des Fingers.
- Die Stegkraft der gezupften Saite trägt seit 34k-7d einen langsam abklingenden Gleichanteil; am Hörort ohne Wirkung.

## Tests

- Je Schritt der enge Filter unter Release-clang grün (zuletzt 147 / 147), danach die Leser des neuen Tempos 29 / 29.
- Testing-MSVC und der volle Lauf stehen aus (am Ende von 8d bzw. mit 34k-11); 1977 Cases.
