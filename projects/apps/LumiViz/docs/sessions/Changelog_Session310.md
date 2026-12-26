# Changelog Session 310 (2026-12-26)

> Der Flügel klingt ab D♯3 nach der Suche an der Aufnahme *Salamander*; fehlende Korpus-Ordner fallen in den Tests auf.

## Geändert

- **Flügel (31i-6, FW1-1 a, FW2 a):** ab Taste 51 neue Kurven für Abklingen, Verstimmung, zweite Schwingungsebene und Anschlag der Saiten;
  der Dämpfer folgt an G2 und G3 einer Messung, der Winkel am Steg ist neu gestellt. Gilt auch für die beiden Glasflügel. Upright, Honky-tonk
  und CP-70 klingen wie vorher. `InstrumentModels` 0.67.0.
- **Lautstärke:** Pegel der drei Flügel neu auf −13,4 LUFS; acht ganze Stücke mit Flügel neu auf die Spitze −1,05 dBFS.
- **Korpus-Tests** sind rot, wenn ihr Ordner fehlt; mit `LUMIVIZ_CORPUS_OPTIONAL=1` (GitHub) melden sie es nur.
- **Handbuch** 1.223.0: Absatz zum Klang des Flügels; die neuen Quellenangaben im Instrument-Creator sind deutsch.

## Prüfung

Größter Sprung der Lautheit von Taste zu Taste 7,7 LU (vorher 11,1), gegen das Mittel der Nachbarn 5,3 (vorher 6,9). Der Satz trifft 221 statt 133 von 438 Größen der Aufnahme.
Drei Dauertests halten Treffer, Sprünge und Winkel fest (31i-7); damit ist Stufe 31 erledigt.
`Loop values`, `Loop peak LV1 a`, `Loop level 27c`, `Loop Salamander 31d-4` und `Loop Freeze 30d` waren seit S307 rot und sind wieder grün.

## Offen / Plan für die nächste Session

- Nächste Stufe nach dem Fahrplan (NST1 a): die fünf übrigen Instrumentenklassen 3, 6, 8, 9 und 11.
- Später: Suche im Bass, die Sprünge mitbewertet; Hörtests mit mehreren Personen.
