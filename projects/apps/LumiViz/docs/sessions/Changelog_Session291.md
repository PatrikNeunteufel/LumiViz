# Changelog Session 291 (2026-12-18)

> Geklärt ist, warum die Lippe mit zwei Schwingungen an den Blechblasinstrumenten wenig Luft durchlässt und die Posaune
> in der Tiefe leise und dunkel macht: Der Ton sitzt genau auf der Resonanz des Instruments, und dort nimmt es am
> wenigsten Luft an. Entschieden ist, die zweite Schwingung in der tiefen Lage schwächer zu führen. Am Klang ändert
> sich noch nichts; die Werte kommen mit dem Bau der Instrumente.

## Neu

- Herleitung unter `docs/modellierung/lippe-rohr/2026-12-18_S291_herleitung_fluss_lippe.md`.
- Der Messfall `LUMIVIZ_34M10G2C_MESSUNG` schreibt je Punkt der Kennlinie sieben innere Größen der Lippe (Anteil der
  Periode mit offenem Spalt, größter und mittlerer Spalt, Kesseldruck gegen den Blasdruck, Spitze des Flusses, Phase
  und Betrag von Druck zu Fluss am Grundton) und nimmt drei neue Schalter (`…_VERH`, `…_GUETE2`, `…_QUERGESETZ`).
- Kern `lipReed` und die Analyse der Anblasschwelle: die Stärke der zweiten Schwingung als Gesetz über der
  Lippenfrequenz (`lippeQuerBeiHz`, `lippeQuerExponent`, `lippeQuerHoechstens`), abgeschaltet — jeder Ton klingt wie
  vorher.
- Auswerter `proben/2026-12-18_S291_fluss_blick.py` und `…_fluss_gleicher_druck.py`, 43 Messläufe der Kennlinie und
  zwei der Reichweite (`proben/2026-12-18_S291_*`).
- Neue Vergleichsgrößen aus vorhandenen Quellen: Fluss, Lage des Tons zur Resonanz und Schließzeit der Lippe an sieben
  Posaunisten (Boutin u. a. 2015); Resonanzen menschlicher Lippen (Newton 2009).

## Entschieden

- **LQ1 a:** die Stärke der zweiten Schwingung folgt der Lippenfrequenz — a₂ = 1,1 · (f_L / 185 Hz)², höchstens 1,1.
  Unter 185 Hz ist sie schwächer, darüber wie bisher. Das ändert LW1 a.
- **LQ2 a:** der Luftfluss wird gegen einen Bereich aus zwei Messungen berichtet (sieben Posaunisten bei Boutin, die
  bequeme Stärke bei Fréour); Fréours lautestes Spiel bleibt als bekannte Abweichung stehen.
- BF1 a und BF2 a (Blasdruck, Deckel 25 kPa) sind mit dem Gesetz nachgeprüft und bleiben.

## Befund

- Mit zwei Schwingungen öffnet die Lippe im Takt mit dem Druck im Mundstück; der Ton sitzt auf der Spitze der
  Impedanz. Die Posaune zeigt der Lippe dort am Grundton 15–27 MΩ, mit einer Schwingung 2,7–10 MΩ.
- Fläche der Öffnung, Anschlag der Lippen und der von der Lippe verdrängte Fluss beheben es nicht; Werte nach der
  Messung an menschlichen Lippen sind mit dem Lippenmodell nicht spielbar.
- Eine überall schwächere zweite Schwingung richtet die Posaune und verstimmt Trompete und Alphorn.
- Mit dem Gesetz: Posaune alle 35 Tasten mit dem Pedalton, Lautheit über den Umfang 21,4 LU statt 33,1 (Grenze 22);
  Trompete unverändert; Alphorn 20 von 20 Tasten im Mezzoforte und Fortissimo, 18,1 LU statt 22,4.
- Es kostet: die Schwelle der tiefsten Töne der Posaune liegt 11 % über der Messung, der Ton liegt dort gut einen
  Halbton über der Resonanz, und für das Gesetz gibt es keine Quelle.

## Geändert

- `InstrumentModels` 0.55.0, `InstrumentMeasure` 0.28.0; Konzept 0.178.0, Offene Punkte 1.543.0.

## Offen / Plan für die nächste Session

- 34m-10g-2d (Stimmer; das Gesetz nachstellen: Knick an den Tasten 54–56 der Posaune, Schwelle an B♭2), dann die
  Instrumente (34m-10g-3).
- Testing-MSVC ist in dieser Sitzung nicht gebaut.
