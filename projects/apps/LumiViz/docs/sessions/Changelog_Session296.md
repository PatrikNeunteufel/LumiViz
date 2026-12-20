# Changelog Session 296 (2026-12-20)

> Gebundene Noten am Blech lassen sich jetzt im Instrument-Editor setzen, und ihre Werte im Instrument-Creator stellen. *Expression* bläst an
> Blech und Zungeninstrumenten schwächer, statt den Ton nur leiser zu drehen.

## Neu

- **Legato, Soft tongue und Slide am Blech im Instrument-Editor** (34m-10h-4, XB2 a): Rechtsklick → *Bind to the previous note*, oder Noten
  markieren und L, T oder S drücken. Bögen, Striche und Pfeile zeigen die Bindung; ein rotes „!“ mit Tooltip sagt, warum eine Note nicht bindet.
- **Bound notes im Instrument-Creator**: sechs Regler dafür, wie Posaune, Trompete und Alphorn binden, mit *Defaults*. Was ein Instrument nicht hat,
  steht grau.

## Geändert

- ***Expression* an Posaune, Trompete, Alphorn, Akkordeon, Harmonium, Melodica und Mundharmonika** (XB1 a): sie senkt den Anschlag in dB. Die
  Lautstärke folgt der Kurve wie bisher (0,5 = −12 dB), der Ton wird im Leisen dunkler. Elf mitgelieferte Loops klingen dadurch anders. *breath*
  unter 1 wirkt genauso.
- Die Lunge verbraucht bei leiser *Expression* weniger Luft; `alphorn_breath_demo` braucht im ersten Muster nur noch ein Atemzeichen.
- Eingefrorene Clips gelten als veraltet (Klangfassung 8).

## Behoben

- Die Kürzel für *Growl*, *Fall* und *Doit* fehlten an Blech-Noten im Raster.

## Bibliotheken

- `InstrumentCore` 0.24.0 (`ParameterAngabe::einstellbar`, `KernTyp::ohneWirkung`), `InstrumentModels` 0.60.0 (`dynamik::anStufeMitFaktor`, `stufenVerlauf`).
