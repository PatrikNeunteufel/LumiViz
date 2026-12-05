# S243 — HM2 a nur an der VCSL-Harfe

> **Datum:** 2026-12-05  
> **Zweck:** Vorlage QL2 (34k-9): tragen die Verluste der Metallsaiten der Harfe (HM2 a) auch ohne die TU-Harfe
> (Weinzierl 2017, im Register nicht auslieferbar, G F-D1)?

Kopie der Probe `../2026-12-01_S229_harfe_metallsaiten/` mit einer Änderung in `raster.py`: das Ziel je Band ist der Median der
VCSL-Harfe allein (`mf = Zf["VCSL"]; ms = Zs["VCSL"]`), nicht das geometrische Mittel aus VCSL und TU. Gerechnet mit
`raster2.py`, Ausgabe `raster2.txt`.

Ergebnis (Form η_A nach Valette, Grenze Le Carrou ≤ 0,12): die Werte von HM2 a (η_F 2,5·10⁻⁵, η_A 0,2 1/s, η_B 1,2·10⁻²) liegen mit
0,451 Oktaven gleichauf mit dem besten Kandidaten (2,5·10⁻⁵, 0,2, 1,0·10⁻²); mit VCSL und TU waren es 0,523 Oktaven
(`../2026-12-01_S229_harfe_metallsaiten/raster2.txt`). Ohne Grenze wäre der beste Kandidat 0,292 Oktaven (0, 0,4, 1,0·10⁻²) — wie mit
beiden Harfen über der Grenze von Le Carrou (0,201 / 0,204).
