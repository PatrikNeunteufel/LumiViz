# Changelog Session 225 (2026-11-28 bis 2026-11-29)

> Diese Sitzung hat 34k-7d-4 (d) gebaut: Hörort und Lautheit des Kerns `pluckedString` (Rechenfassung 2) gegen den Bezug.
> Jede Abweichung wurde an der Ursache behoben (VB1 a, ZT1 a, SU1 a, GH1 a, ZI1 a, VF1 a, CE1 a); 34k-7d-4 (a)–(e) sind
> an 22 Fällen grün.

## Entscheide (Konzept 0.94.0 bis 0.98.0)

- **VB1 a:** Die Antwort des Bodens trägt 20 ms Vorlauf; die Faltung liegt um den Vorlauf nach vorn.
- **ZT1 a:** Die Quelle des Zupfs rechnet mit der Impedanz, mit der auch der Steg rechnet; Prüfung der Kraft über 4 kHz.
- **SU1 a:** Die Saitenschleife läuft bei 96 kHz, der Kern bleibt nach außen bei 48 kHz; Tafel für 96 kHz.
- **GH1 a:** Die Lautheit in (d) wird mit geglätteter Abstrahlung gemessen, der Weg des Programms an derselben Kraft.
- **ZI1 a:** Die steife Saite am Steg gelenkig und genau, in Bezug und Kern.
- **VF1 a:** Der Verlust des Umlauf-Filters direkt an ln|H| / ln|E| angepasst, an Gitarre, Laute und Oud gebunden.
- **CE1 a:** Die Kette je Taste sucht bis 0,3 Cent (bis 60 Biquads); UL2 a bleibt die Prüfschwelle.

## Neu

- `InstrumentModels` 0.13.0 bis 0.16.0: `zupf/Schleife` bei 96 kHz, `Welle::steife`, `umlauf::Verlust` als Verstärkung und
  Abschnitte, `Saitentafel::verlustAn`; `InstrumentMeasure` 0.10.0 / 0.11.0: Entwurf in jedem Takt, Verlust direkt,
  `kCentZiel`, `kKetteZiel`.
- `loop/Boden`: `bodenAntwort` mit Vorlauf, `bodenAusklang`; `kKlangfassung` 6, Pegel `grand_piano` 4.7215.
- Tests: „34k-7d-4 Hoerort und Lautheit gegen den Bezug“, „Loop Koerper Vorlauf der Antwort (VB1 a)“; der Bezug trägt 22
  Fälle (dazu Laute 39 / 43, Harfe 25 / 45 / 48).
- Proben `docs/modellierung/gezupfte-saite/proben/2026-11-28_S225_*` und `2026-11-29_S225_*` (darin `…_verlust_direkt/`
  mit README).

## Geändert

- `werte/zupf_umlauf.json`: 96 kHz, Format 2 (`lossGain`, `lossSections`, `lossGainSeries`, `lossSeries`), alle fünf neu;
  164 Einträge, jede Stelle hält UL2 a, keine Ausnahme mehr.
- `werte/zupf_pruefstand.txt` (22 Fälle), `werte/zupf_ic.txt` (45 Abdrücke), `loop_werte.txt`, `klangfassung.txt` neu.
- Offene Punkte 1.440.0, Herleitung S205 1.8.0, Modul-Doku `InstrumentModels`, `InstrumentMeasure`, Spielweisen_Konzept.

## Befunde

- Der frühere Verlust-Entwurf (Bank & Välimäki) verfehlte den Grundton bis 14 % je Umlauf; die Grenze war der Entwurf,
  nicht die Ordnung 8. Die Aussage „höhere Ordnung nicht besser“ (SU1 a) ist damit hinfällig.
- Ein um 1 Cent verstimmter Teilton neben einer Körpermode klingt anders aus (Harfe 45 −0,28 dB): 3 Cent genügen für die
  Lage, nicht für das Abklingen am Körper.
- Harfe T90: die beste Anpassung trug ein verstecktes Paar aus Pol und Nullstelle (787 Takte Laufzeit, Umlauf 65).
- Endstand (d): Gitarre ≤ 0,002, Laute ≤ 0,007, Oud ≤ 0,007, Harfe ≤ 0,007, Cembalo ≤ 0,031 LU; Abfall ≤ 0,04 dB; Weg des
  Programms ≤ 0,004 LU.
- Bekannt: Harfe mit starrem Steg 6 Tasten über 10 Cent (34k-7f).
