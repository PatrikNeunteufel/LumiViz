# Changelog Session 231 (2026-12-02)

> Diese Sitzung hat EK1 a (Feinzug am Grundton) entschieden und gebaut und den Körper der Laute nach VG1 b gegen die ganze
> gemessene Kurve gesucht; der neue Bauplan (LK5 a) ist entschieden, aber noch nicht gebaut.

## Entschieden

- **EK1 a:** jede Saite über ihren Zug auf den ersten Teilton mit Steife am starren Steg gestimmt, alle fünf Instrumente.
- **VG1 b:** Verstimmung des Grundtons bleibt an Gitarre und Oud; der Körper der Laute wird gegen die ganze Kurve von
  Woodhouse 2021 Abb. 1 nachgestellt.
- **TL1 a:** Teiltöne der Chöre mit zwei Saiten werden gegen die Rechnung mit dem Filter der Tafel geprüft.
- **VK1 a:** VL7 a prüft die Lage der Teiltöne und den Rest statt der Faktoren der Anpassung.
- **LK1 a bis LK5 a:** Zielgrößen (ganze Kurve, Spitzen, Breiten), Suchraum (mit Holz, dann Holz fest), Güte der Luft frei,
  Rand als Drehfeder, Bauplan aus der dritten Suche mit bekannten Abweichungen.

## Neu

- `zupf::gestimmtAmZug` (`InstrumentModels` 0.23.0); im Prüfstand S199 `gestimmt`.
- Bezug S222 mit `teiltonfilter` (Reihen der Tafel längs der Bünde, Glied am Grundton); die Rechnung des Filters steht dort,
  die Probe S228 nimmt sie von dort. Bezug S227 mit `punktfilter` an der Harfe.
- Suchgerüst `proben/2026-12-02_S231_laute_suche.py` mit Ordner `…_laute_suche/` (eingefrorene Basis, drei Suchen).
- Proben `proben/2026-12-02_S231_harfe_einklang.*`, `…_laute39_teilton11.*`, `…_messung_feinzug_cembalo_oud.md`,
  `…_laute_abb1_lesen.py`, `…_laute_admittanz.*`.

## Geändert

- `werte/zupf_umlauf.json` ganz neu (222 Einträge, alle halten UL2 a), `zupf_pruefstand`, `zupf_mitschwingen`, `zupf_pedale`,
  `zupf_tastenstoss`, `zupf_lautenzug`, alle 45 Abdrücke in `zupf_ic` (Journal J83).
- Tests: 34k-7c Ziel und Stichtasten gegen die gleichstufige Tonhöhe; VL7 a nach VK1 a; Schleife gegen den Bezug nach TL1 a;
  Messfall 34k-7f ohne die Probe `LUMIVIZ_34K_FEINZUG`.
- Konzept 0.110.0, Offene Punkte 1.454.0, Übernahme-Journal 0.24.0, Bericht S230 1.1.0, `InstrumentModels.md` 0.23.0,
  `Solution.json`.

## Befunde

- Am Lautenkörper war Dämpfung gegen zu kleine modale Massen getauscht: Bänder bis +11 dB über der Messung, Spitzen 1,6- bis
  3-mal zu breit. Die beste Fassung kommt auf Schärfe 1,52 statt 3,4; Breiten 341 / 476 Hz und die Bänder 290–450 /
  700–1000 Hz trifft keine Suche (Modell der Decke auf starrer Muschel).
- Der nachgiebige Rand geht bei großer Drehfeder nicht ganz in den eingespannten über (358 gegen 366 Hz).

## Tests

- Eng `*34k-7*,*InstrumentModels 34d*,*Instrument Quellen*,*Instrument Stimmen*,*Instrument-Creator*,*34k-3*,*VL7 a*,*InstrumentModels 34k*,*InstrumentCore*,*HM2 a*`
  86 / 86 unter Release-clang und Testing-MSVC (nach EK1 a, TL1 a, VK1 a); kein voller Lauf; 1960 Cases.
