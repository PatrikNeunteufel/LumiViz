# Changelog Session 326 (2026-12-30 bis 2026-12-31)

> Stufe 37, die Rohrblattinstrumente, ist erledigt (37-6 bis 37-11). Gehört ist noch nichts davon.

## Neu

- **Sechs gerechnete Rohrblattinstrumente:** Klarinette, Sopran-, Alt- und Tenorsaxophon, Oboe und Fagott, aus dem neuen Kern `reedPipe`. Übersicht mit Werten, Quellen, Zielgrößen und bekannten
  Abweichungen: [Bericht der Klasse](../modellierung/rohrblatt-rohr/README.md).
- **Spielweisen im Instrument-Editor:** Staccato, Slap, Flatterzunge, Subtone, Growl, Triller mit Tempo und Beginn, Fall, Doit, gebundene Noten; Atem und Lunge wie am Blech.
- **Loops:** `woodwinds_demo`, je Instrument ein Loop mit 16 Spielweisen, dazu Mozarts Trio KV 498 „Kegelstatt“ ganz, drei Sätze für Klarinette, Bratsche und Flügel, Takt für Takt am Druck von 1879
  geprüft ([Bericht](../modellierung/rohrblatt-rohr/recherche/2026-12-31_S326_ganze_stuecke_rohrblatt.md)).
- **Hörliste `rohrblatt_37`** mit 144 Klängen, darunter Vergleiche mit Aufnahmen.
- **Leser für LilyPond-Sätze** (`asset/loop/lily_score.py`).

## Geändert

- **Dateien:** `.lvloop` Fassung 28 (neue Spielweisen und Triller an der Note).
- **Namen:** Der bisherige Klang „Sax“ heißt *Synth Sax*, die Aufnahme „Alto Sax“ *Sampled Alto Sax*; beide klingen wie vorher.
- **MIDI-Import:** Klarinette, Saxophone, Oboe und Fagott bekommen die neuen Instrumente. Passt eine Stimme nicht in den Umfang, nimmt sie das *Synth Sax*.
- **Bibliotheken:** `InstrumentCore` 0.37.0, `InstrumentModels` 0.94.0, `InstrumentMeasure` 0.42.0. Kurze FFTs rechnen schneller, mit demselben Ergebnis.
- **Archiviert:** die Vorlage der Klasse 8 aus InstrumentsCalculation und ihre Hörliste.

## Behoben

- Der Bezugspegel der sechs neuen Instrumente war gerundet gespeichert, höchstens 6 Millionstel daneben. Kein hörbarer Unterschied.

## Entschieden

- RO16 a bis RO33 a ([Konzept §6b](../audio/Instrumente_IC_Konzept.md)).

## Prüfung

- Lauf am Stufenende unter Release-clang ohne ganze Stücke: 2403 Fälle (Unit 1176, Integration 794, Referenz 433), 2401 im Lauf grün, die zwei roten danach grün (Bezug der sechs Dateien berichtigt; „Retune on the harp“ allein gefahren); Testing-MSVC die betroffenen Fälle: Unit 1176 / 1176, Loop-Fälle der Integration 479 / 480, Referenz `*37-*` 15 / 15 und `*34m-*` 67 / 67; dort bleibt „Retune on the harp“ an seiner Zeitgrenze rot (allein 3,5 s statt 2 s, bekannt seit S309).
- Die drei Sätze von KV 498: Spitze, Loop-Werte und gebundene Noten unter beiden Compilern grün. Die übrigen ganzen Stücke sind nicht gefahren.

## Offen / Plan für die nächste Session

- Fuks 1998 lesen (Luftfluss von Klarinette und Altsaxophon, RO26 a).
- Hören: `rohrblatt_37`, `woodwinds_demo`, KV 498.
- Nächster Schritt: Stufe 38, Luftstrahl (Flöten). Zuerst die Quellen, dann der Teilplan.
