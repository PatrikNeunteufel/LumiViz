# S229, HM1 a — Abklingen der Metallsaiten der Harfe

> **Datum:** 2026-12-01
> **Zweck:** Verlust (η_F, η_A, η_B) der elf Metallsaiten gegen Aufnahmen; Vorlage HM2.

- `tu.m` (Octave, `pkg load netcdf`): SOFA der TU-Harfe (ff, b0 … g2) nach `.mat`; `edc.py <ordner>` misst VCSL (E1 … F2) und TU je
  Teilton, Ergebnis `edc.json` (Quelle, Datei, Sollton, n, Hz, früh, spät in 1/s). Früh / spät: Steigung des Energieabfalls nach
  Schroeder, 0 … −12 und −18 … −33 dB, Rauschen abgezogen (mittelt Schwebungen).
- `esprit.py`: Komponenten je Teilton, an synthetischen Tönen geprüft. **Nicht für die Vorgaben benutzt:** die Tonhöhe sinkt beim
  Ausklingen (Zug der laut gezupften Saite), ESPRIT zerlegt dieses Gleiten in Schein-Komponenten.
- `fit.py`: Auswahl der Dateien mit sicher verfolgter Teiltonleiter (15 von 22), Quantile. `modell.py`: zwei Polarisationen mit Steg und
  Dämpfer der Körperdatei, Raten in derselben Definition, **gerechnet, nicht am Ton gemessen; ohne mitschwingende Saiten**.
- `raster.py`, `raster2.py`, `boot.py`, `folgen.py`: Kandidaten, Grenze aus Le Carrou 2009, Unsicherheit über die Dateien, Folgen für
  Lautheit und Nachklang. Ausgaben `*.txt`.
