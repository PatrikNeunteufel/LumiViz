# Changelog Session 317 (2026-12-28)

> Die Körper von Cello und Viola sind gebaut, der des Kontrabasses liegt bereit. Gegriffene Töne der gestrichenen Saite verlieren
> Energie am Finger.

## Neu

- **Körper des Cellos** `cello.lvinstbody` (BO14 a): Moden nach Mansour 2016, Abstrahlung je Band nach Iowa im ff.
- **Körper der Viola** `viola.lvinstbody` (BO15 a): Stegadmittanz nach Maestre u. a. 2013, Abstrahlung nach Iowa im ff.
- **Körper des Kontrabasses** (BO16 a): Rezept `make_double_bass.py`; der Körper selbst ist nicht im Repo, bis die Lizenz der Messdaten von
  Rau u. a. 2023 geklärt ist.
- **`InstrumentModels` 0.69.0:** Verlust am Finger an gegriffenen Tönen (`Finger`, `stoppedValues`, BO17 a). Leere Saiten rechnen gleich
  wie vorher.
- Vier Berichte unter `docs/modellierung/bogen-saite/2026-12-28_S317_*`.

## Geändert

- Die drei Violinen strahlen über 4 kHz nach dem Mittel aus TU-Note und Iowa ab (BO12-2 a, ersetzt BO12-1 a).

## Prüfung

- `UnitTests` 1135 / 1135 unter Release-clang und Testing-MSVC. Integrations- und Referenztests nicht gefahren.

## Offen / Plan für die nächste Session

- 36-6: Bogenführung herleiten, Haltepunkt „Weg der Stärke“.
- Leere Saiten klingen bei Iowa 2,6-mal so schnell ab wie gerechnet, bei Percival 2013 nicht.
- Lizenz der Messdaten des Kontrabasses.
