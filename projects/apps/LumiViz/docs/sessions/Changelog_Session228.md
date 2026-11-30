# Changelog Session 228 (2026-11-30)

> Diese Sitzung hat 34k-7d-6 gebaut: Tastenstoß und Lautenzug des Cembalos, die Pedale der Harfe im Kern `pluckedString`. Die
> Schnittfolge 34k-7d ist damit fertig.

## Entscheide (Konzept 0.101.0 bis 0.103.0)

- **GZ10-1 a, GZ10-2 a, GZ10-3 a:** Der Tastenstoß bewegt den Steg, an dem die Saite hängt; 10/9 dB je dB Stufe; ohne Körper
  keiner.
- **PD2 a:** An der Harfe schwingen die Saiten mit, deren klingender Ton unter dem Diagramm 0, 5 oder 7 Halbtöne modulo 12 von
  der Note liegt.
- **PD3 a:** Das Diagramm bestimmt die gespielte Saite (♮ vor ♯ vor ♭; unspielbar: die Saite der Taste).
- **PD4 a:** Je Saite und Stellung ein eigener Eintrag der Tafel des Umlauf-Filters (138 an der Harfe).
- **WA1 a:** Zwei Rechercheaufträge (Notenende, Drahtverluste des Cembalos) geschrieben, Start nach Freigabe.
- Der Kipppunkt von GZ11 a und ZN1 a tritt nicht ein: der Lautenzug ist im Takt passiv.

## Neu

- `InstrumentModels` 0.18.0 bis 0.20.0: Gruppen *Key knock* (`knockImpulse`, `knockWidth`, `knockPerStep`), *Buff stop*
  (`buffStop`, `buffResistance`, `buffDistance`), *Pedals* (`pedalC` … `pedalB`), `pedalMechanism`; `sattelBei`,
  `sattelfilterFuer`, `Harfensaite`, `gespielteHarfensaite`, `pedalstellungen`; `UmlaufEintrag::saitenTaste` (`stringKey`).
- `InstrumentMeasure` 0.12.0: `entwirfUmlaufPedale`.
- Bezüge `werte/zupf_tastenstoss.txt`, `werte/zupf_lautenzug.txt`, `werte/zupf_pedale.txt`; `werte/zupf_umlauf.json` mit 58
  Einträgen mehr.
- Tests „34k-7d-6 Tastenstoss gegen den Bezug“, „34k-7d-6 Lautenzug gegen den Bezug“, „34k-7d-6 Lautenzug: passiv an jeder
  Taste …“, „34k-7d-6 Pedale …“; „34k-7d-5 Mitschwingen gegen den Bezug“ mit den fünf Pedal-Fällen.
- Proben `docs/modellierung/gezupfte-saite/proben/2026-11-30_S228_*`.

## Geändert

- An der Harfe schwingen in C-Dur an F, H und den schwarzen Tasten andere Saiten mit als bisher (PD2 a).
- Herleitung S205 1.12.0, Offene Punkte 1.446.0, `InstrumentModels.md` 0.20.0, `InstrumentMeasure.md` 0.12.0.

## Befunde

- Tastenstoß gegen den Bezug: geglättet ≤ 0,036 LU, Kraft ≤ 0,015 dB, Kraft der Saite aus dem Stoß ≤ 0,004 dB.
- Lautenzug gegen den Bezug: geglättet ≤ 0,017 LU, über 4 kHz ≤ 0,29 dB; am heutigen Bezug −1,75 LU (Median), Abfall
  2,2-fach, C6 +3,9 Cent — die Zielgrößen von GZ11 a halten.
- Pedale gegen den Bezug: geglättet ≤ 0,004 LU; an den mitschwingenden Saiten bis 0,43 / 0,91 dB neben dem genauen Umlauf,
  ≤ 0,074 dB neben der Rechnung mit dem Filter der Tafel (Saiten im Einklang hängen an Zehntel-Cent).
- Alle 58 neuen Einträge der Tafel halten UL2 a (≤ 0,30 Cent, ≤ 1,3 %).
