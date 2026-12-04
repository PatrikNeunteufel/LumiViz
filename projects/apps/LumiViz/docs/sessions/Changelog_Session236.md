# Changelog Session 236 (2026-12-04)

> Diese Sitzung hat den vierten Schritt von 34k-8d begonnen, den Slide. Der Verlust je Slide ist gebaut und geprüft; das
> glatte Gleiten ohne Bünde ist gebaut und gegen die exakte Saite mit bewegtem Ende im Band bestätigt, je Teilton aber offen.
> Dazu wurde das Projektverzeichnis aufgeräumt (55 → 30 GB).

## Entschieden

- **GW1 a:** der Widerstand eines Slide folgt über die Gleitdauer einer Glocke (sin²), die Höhe auf den Verlust gesucht.
- **GW2 a:** das Fenster ist wenigstens einen Umlauf lang; die Höhe ist an der Energie der Welle über ihre Phase gesucht.
- **GW3 a:** das glatte Gleiten wird je Teilton auf demselben Ton geprüft.
- **GW4 a:** die Abweichung je Teilton wird zuerst geklärt, in einer eigenen Sitzung mit Fable.

## Neu

- **Verlust je Slide:** Wert `slideLoss` (2 dB) in *Left hand*; je Slide ein Widerstand am Saitenende über die Gleitdauer.
- **Glattes Gleiten (Oud):** die Welle wächst beim Verkürzen und fällt beim Verlängern wie 1 / L (E / ω bleibt); beim glatten
  Verlängern ruht kein Stück.
- `Handweg::bundlos()` in `InstrumentCore` 0.14.0; `InstrumentModels` 0.27.0.
- Probe `docs/modellierung/gezupfte-saite/proben/2026-12-04_S236_slide_glatt.py`: die Saite mit bewegtem Ende exakt nach
  d'Alembert gegen ein Abbild des Rings.
- Neuer Fall „34k-8d-4 Slide“.

## Geändert

- Konzept 0.126.0, Herleitung der gezupften Saite 1.19.0 (§10a), Offene Punkte 1.466.0, Modul-Doku `InstrumentCore` 0.12.0
  und `InstrumentModels` 0.27.0.
- Slides der Oud abwärts klingen anders als vorher: die Ruhe aus 8d-3 zählte dort mit und gab rund 80 % der Abnahme.

## Befunde

- Die exakte Saite mit bewegtem Ende trifft 20 lg(L0 / L1) auf 0,015 dB; Ruhe und Faktor zusammen hätten abwärts doppelt
  gezählt (−6,30 statt −3,51 dB).
- Der Faktor braucht den gestimmten Umlauf f_s / f₁, nicht den Verzug des Rings (sonst wirkt er zu 70 %).
- Je Teilton an einer einzelnen Saite liegen nach einem Slide schon der Grundton bis 3,5 dB und die Teiltöne 2–6 bis 25 dB neben
  der exakten Saite — Ursache offen (GW4 a). Verdacht: der Ring verschiebt beim Nachführen des Verzugs und beim Wechsel der
  Filter (34k-8c) Energie zwischen Teiltönen; ebenso offen, ob die Messung am Kern trägt.
- Kein tragfähiger Bezug: eine Tafel ohne Verlust (passt nicht zur Quelle) und eine gehaltene Note (klingt anders ab).

## Aufgeräumt

- 212 Einträge aus `out/` und `.claude/handover/` nach `E:\archive\LumiViz\out\` und `…\handover\` archiviert (22,8 GB, je
  Eintrag gegen Anzahl und Bytes geprüft); `out/build/windows-vs-x64-release_dynamic` und `.claude/handover/s231` gelöscht.

## Tests

- Enger Filter unter Release-clang 147 / 148, der eine rote Fall danach auf Meldung umgestellt und grün (148 / 148); kein
  Testing-MSVC, kein voller Lauf; 1978 Cases.
