# Changelog Session 306 (2026-12-23)

> Das halbe Pedal am Flügel: Die Spur *Sustain* stellt den Dämpfer stufenlos, und losgelassene Tasten klingen entsprechend lang nach.

## Neu

- **Halbes Pedal** (31f, HP7-2 a bis HP7-4 a): Werte zwischen 0 und 1 auf *Sustain* heben den Dämpfer teilweise, in 16 Stufen. Es gilt für die
  gerechneten Klaviere, auch für die mitschwingenden Saiten. Der Verlust folgt der Messung von Lehtonen, Askenfelt und Välimäki 2009.
- Loop `half_pedal_demo`; in der Hörliste `stufe_31h` drei Paare (ohne, halbes, ganzes Pedal).

## Geändert

- Loops, deren *Sustain* nur 0 und 1 annimmt, klingen Bit für Bit wie vorher.
- `InstrumentCore` 0.26.0 (`KernAuskunft::daempferSpur`, `KernTyp::daempferAus`), `InstrumentModels` 0.65.0.

## Doku

- Benutzerhandbuch 1.221.0, Spielweisen_Konzept 0.150.0, Offene_Punkte 1.569.0, Übernahme-Journal 0.44.0 (J106), `modell.md` der
  Hammer-Saite, Modul-Doku beider Bibliotheken.

## Tests

- Sechs neue Fälle (2230). `UnitTests` ganz (1109) und die Leser des Geänderten in den beiden anderen Programmen grün unter Release-clang
  und Testing-MSVC. Kein voller Lauf, keine ganzen Stücke.
- Rechenzeit (Release-clang, drei Läufe): Taste 21 höchstens 3,5 %, Taste 40 höchstens 4,5 % der Echtzeit (Grenze 4,6 %). Wartezeit mit durchgehend
  halbem Pedal 1,0–1,1 s.

## Behoben

- `ReferenceTests` rechnete unter Testing-MSVC die Stabspiele falsch, seit die Tests aufgeteilt sind (S304): Zwei Lambdas in `Balken.hpp`
  wurden beim Linken verwechselt. Jetzt stehen dort benannte Funktionen (`InstrumentModels` 0.65.1). Das Programm war nicht betroffen.

## Offen / Plan für die nächste Session

- 31i Feinabstimmung.
