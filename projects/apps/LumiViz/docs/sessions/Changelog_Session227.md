# Changelog Session 227 (2026-11-30)

> Diese Sitzung hat CMakeCraft v0.15.0 eingebunden, 34k-7d-5 gebaut (Mitschwingen je Note im Kern `pluckedString`) und den
> Werkbank-Bericht zum Rahmen der Harfe (Auftrag 36) abgeholt.

## Entscheide (Konzept 0.99.0, 0.100.0)

- **DSP1 a:** Die Schleife löst den Steg in einem Schritt über alle Stegpunkte; der Dämpfer sitzt je Stegpunkt für sich.
- **NF1 a:** Am Notenende dämpft ZN1 a nur die gezupften Saiten, die mitschwingenden klingen frei aus.

## Neu

- `InstrumentModels` 0.17.0: `zupf/Schleife` mit mehreren Stegpunkten (`Schleifenauftrag::punkte`, `SchleifenSaite::punkt`,
  `gezupft`, Kraft je Punkt), `zupf/Zupf` mit `Mitschwingen`, `freieSaiten`, `freiBisStille`; Tafel mit der Gruppe
  *Sympathetic strings* (`none`, `openStrings`, `octavesFifthsFourths`), `rechneAmSteg` je Stegpunkt, Nachklang bis zur
  langsamsten freien Saite. Harfe 20 Saiten (GZ8 a), Gitarre, Laute, Oud die übrigen Saiten leer, Cembalo keine.
- Tests: „34k-7d-5 Mitschwingen gegen den Bezug“ (`LUMIVIZ_34K7D5_PUNKTE=1`), „34k-7d-5 Mitschwingen: Auswahl je
  Instrument, ohne Steg, Notenende (NF1 a)“; `werte/zupf_mitschwingen.txt`.
- Proben `docs/modellierung/gezupfte-saite/proben/2026-11-30_S227_durchgriff_punkte`, `…_freie_saiten` (je `.py` / `.txt`)
  und der Bezug `…_bezug_mitschwingen.py`.
- Bericht `docs/modellierung/gezupfte-saite/recherche/2026-11-30_S227_harfe_rahmen_werkbank.md` mit Gegenlese.

## Geändert

- `cmakecraft.pin` v0.15.0; `Bibliothek_offen.md` (Chomette & Le Carrou 2015, Daltrop u. a. 2012); Herleitung S205 1.9.0
  (Durchgriff, Hörschwelle der Teiltonlage nach Järveläinen u. a. 2001); Offene Punkte 1.443.0; `InstrumentModels.md` 0.17.0.

## Befunde

- Nur je Stegpunkt gelöst ist der Steg an 56–99 % der Frequenzen nicht passiv; an Gitarre 57 fehlen 1,11 dB im Nachklang.
- Die leeren Saiten klingen an Gitarre 57 und Harfe 48 ähnlich laut wie die gezupfte, 5–8 s bis −60 dB.
- Gegen den Bezug: geglättet ≤ 0,007 LU, Abfall ≤ 0,021 dB, Teiltöne ≤ 0,10 Cent, Kraft am gespielten Punkt ≤ 0,012 dB, an
  den freien Saiten ≤ 0,25 dB (0–1 s; Schwelle 0,3 dB, in dieser Sitzung gesetzt).
- UL2 a (3 Cent) liegt am unteren Ende der Hörschwellen aus Järveläinen u. a. 2001 (3,0 bis 17 Cent am obersten Teilton).
- Für die Salvi Orchestra gibt es keine Maße von Säule, Hals und Sockel; KQ70 a ruht weiter.
