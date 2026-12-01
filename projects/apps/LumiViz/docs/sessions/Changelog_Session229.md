# Changelog Session 229 (2026-12-01)

> Diese Sitzung hat die Berichte 37 und 38 der Werkbank abgeholt, den Verlust der Metallsaiten der Harfe neu gesetzt (HM2 a) und
> 34k-7e gebaut: die App rechnet einen Kern mit dem Körper am Steg.

## Entscheide (Konzept 0.104.0, 0.105.0)

- **HM1 a, HM2 a:** Die elf Metallsaiten der Harfe bekommen η_F 2,5·10⁻⁵, η_A 0,2 1/s, η_B 1,2·10⁻², angepasst an zwei Harfen
  unter der Grenze aus Le Carrou u. a. 2009.
- **RU1 a:** Der Kern nennt seine feste Rate; die App rechnet die Schicht bei ihr und setzt den Ton einmal um.
- **BZ1 a:** `rechneZupfClip` entsteht neu als Bezug der Linearität.
- **NK1 a:** Der Ton endet am Druck (−60 dB über 0,4 s nach dem Notenende, spätestens bei 30 s), in Blöcken gerechnet.
- **Capo** (Lesart aus ZK2 a): der Unterschied zwischen Lage und Bund; die leeren Saiten klingen um so viele Bünde höher.

## Neu

- `InstrumentCore` 0.11.0: `KernAuskunft::festeRate`, `Stegrechnung`, `Tonkern::beginneAmSteg`, `Umsetzer.hpp`.
- `InstrumentModels` 0.21.0 (HM2 a) und 0.22.0: `Schleife` in Stücken, mehrere Zupfe, `baueZupfClip` / `rechneZupfClip`, `capoAus`.
- App: `loop/StegTon` (Faltung je Stegpunkt, Ende am Druck), `BodenImKlang::steg`, `bodenDatei`.
- Berichte `recherche/2026-12-01_S229_*_werkbank.md`, Proben `proben/2026-12-01_S229_*`.
- Tests: „34k-7e …“ (Umsetzer, blockweise, Linearität, Capo, Ton am Steg, Instrument bei jeder Rate), Messfall HM2 a.

## Geändert

- `werte/zupf_umlauf.json` (33 Einträge der Harfe), `zupf_pruefstand`, `zupf_mitschwingen`, `zupf_pedale`, `zupf_ic` (J82).
- `instrumentAbdruck` und der Abdruck beim Einfrieren tragen den Inhalt der Körperdatei (auch beim Flügel).
- Der Instrument-Creator zeigt *Body* auch für Kerne mit dem Körper am Steg.
- Stichtaste Harfe 27 in `test_InstrumentMeasureUmlauf` nach HM2 a (69 / 25; die Probe gibt dasselbe).

## Befunde

- Keine der fünf Zeiten des Notenendes hat eine Quelle; NF1 a ist an der Harfe gemessen bestätigt.
- Kernton der Harfe mit HM2 a 0,57 Oktaven an den Aufnahmen (bisher 0,97).
- In Stücken Bit für Bit wie am Stück; Clip minus Summe der Noten ≤ −249 dB; Umsetzer ≤ −128,9 dB im Durchlass.
- Die Summe der App liegt bei 1–2 s an der Gitarre 9,7 dB über und an der Harfe 5,9 dB unter dem vollen Clip mit Dämpfern
  (Leistung der Stegkraft; bewusst nach GZ3 a und NF1 a).
