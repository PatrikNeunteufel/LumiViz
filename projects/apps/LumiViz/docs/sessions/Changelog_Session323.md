# Changelog Session 323 (2026-12-29 bis 2026-12-30)

> Violine, Viola und Cello liegen jetzt als gerechnete Instrumente bei, einzeln und als Gruppen zu acht Spielern, dazu Mozarts *Eine kleine Nachtmusik* in vier Loops. Stufe 36 ist damit erledigt.

## Neu

- **Instrumente (36-10):** `violin`, `viola`, `cello`, `violin_section`, `viola_section`, `cello_section`. Der MIDI-Import gibt ihnen die passenden Programme.
- **Loops:** je Instrument einer mit zwölf Spielweisen, `bowed_strings_demo`, und unter `full/` die vier Sätze von KV 525 (36-11).
- **Hörlisten** `ensemble_36` (36-9e) und `bogen_36` (36-10f), zum Teil gegen Aufnahmen.
- **Quellen der Körper** in `CREDITS.md` (36-10g).
- **Bericht der Klasse** [Bogen und Saite](../modellierung/bogen-saite/README.md) (36-12).

## Geändert

- Die bisherigen Klänge `violin` und `strings` heißen `synth_violin` und `synth_strings`; der Klang ist gleich.
- `InstrumentModels` 0.81.0. Benutzerhandbuch 1.232.0.
- Die Vorlage der Klasse 3 aus InstrumentsCalculation und ihre Hörliste sind archiviert.

## Behoben

- **Stocken**, während die Töne eines Loops gerechnet werden: Der Spieler plant je Änderung nur noch einmal. Längster Takt am 1. Satz von KV 525 1495 → 13 ms.
- **Tremolo** der Streicher klang 12 bis 14 Cent zu tief (BO48 a).

## Entschieden

- BO41 a, BO42 a, BO43 b, BO44 a, BO48 a bis BO52 a ([Konzept](../audio/Instrumente_IC_Konzept.md) §6b). Offen: BO45.

## Bekannte Abweichungen

- Cello F3 im Tremolo 17,5 Cent zu tief; *Col legno* 19 bis 32 dB leiser als *Arco*; *Tasto* und *Ponticello* an einzelnen Tönen kaum zu unterscheiden. Alle im Bericht der Klasse.
- Der Kontrabass liegt nicht bei, bis die Lizenz seiner Messdaten geklärt ist.

## Prüfung

- Lauf am Stufenende unter Release-clang ohne ganze Stücke 2340 / 2340; Testing-MSVC Unit 1138 / 1138, betroffene Integrationsfälle 122 / 122, Bogen-Referenz 31 / 31.

## Offen / Plan für die nächste Session

- Stufe 37, Rohrblatt. Der Klang der Streicher ist nicht gehört.
