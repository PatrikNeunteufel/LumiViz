# Changelog Session 245 (2026-12-06)

> Diese Sitzung hat vor dem Teilplan 34m die IC-Vorlage der Klasse 7 (Kern `Blech`) gebaut und am gerechneten Ton gemessen.
> Am Programm ändert sich nichts.

## Entschieden

- **M1 a:** Die Vorlage misst Opus in dieser Sitzung; den Teilplan 34m macht eine eigene Sitzung mit Fable auf dem Befund.

## Neu

- Befund `docs/modellierung/lippe-rohr/2026-12-06_S245_befund_ic_vorlage.md` mit Programmen, Bauskript und Rohausgaben unter
  `docs/modellierung/lippe-rohr/proben/`.

## Geändert

- README der Klasse 7 verweist auf den Befund.
- Offene Punkte 1.478.0.

## Befunde

- Der Bau rechnet wie IC (drei Abdrücke gleich `abdruck_msvc.txt`).
- Das Alphorn spielt fast nicht: NaN an F♯2–C3, stumm bis H4, nur C5 und C♯5 klingen. Ursache eingegrenzt, nicht klein:
  Druck über P_max, wo die Anblasschwelle fehlt; die von der Posaune übertragene Lippe öffnet in der tiefen Lage rechnerisch
  auf Zentimeter; das Schmettern macht aus dem anwachsenden Druck NaN.
- Posaune 45,5 LU, Trompete 29,2 LU Lautheit über den Umfang (LP3 a: 15 LU).
- Die Bohrung ist nicht passiv (|R| bis 1,09 aus den Kegeln).
- Die Geometrie des Alphorns in der Vorlage liegt hinter den gegengelesenen Quellen S202 / S203 zurück.

## Tests

- Keiner gelaufen (keine Änderung am Programm). **2002 Cases.**
