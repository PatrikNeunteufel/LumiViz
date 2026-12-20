# Changelog Session 297 (2026-12-20)

> Die ganzen Stücke für Trompete, Posaune und Alphorn spielen jetzt mit ihren Bindebögen. Gebundene Töne der Trompete brechen im Leisen kaum noch ein.

## Geändert

- **Bindebögen in den ganzen Stücken** (34m-10h-5): die Solostimmen von *Fantaisie brillante* (Arban), *Morceau symphonique* (Guilmant) und
  *Kühreihen der Appenzeller* sind aus den Vorlagen gebunden statt Note für Note gestoßen. Im Kühreihen bindet das Alphorn nach den Silben der
  Singstimme (KH7 a).
- **Trompete, Ventile in gebundenen Noten** (BH4 a): *Valve time* 10 statt 20 ms. Vorher brachen leise Bindungen mit Ventilwechsel ein, am
  deutlichsten in der 2. Variation des Arban.
- Kühreihen etwas lauter (Spitze wieder −1,2 dBFS).

## Behoben

- **Fantaisie brillante:** 26 übergebundene Noten wurden neu angestoßen, jetzt klingen sie durch. Falsche Töne in den Takten 38, 70, 100 und 127.
- **Morceau symphonique:** falscher Ton in Takt 4.
- **Kühreihen der Appenzeller:** falscher erster Ton in den Takten 5, 25 und 76.

## Bibliotheken

- `InstrumentModels` 0.61.0 (`valveTime` 10 ms).

## Tests

- Neu: Wächter über alle 192 leisen Ventilbindungen der Trompete bis zur großen Terz; Schreiber der Hörliste `boegen_34m10h5`
  (`LUMIVIZ_BOEGEN_LISTE=<hoerort>`). Der Kipper-Messfall misst auch gebundene Noten.
- „Loop Saiten 23b“ zerlegt die Namen der Töne, statt nach „:a“ zu suchen (`inst:alphorn` trug es im Namen).
