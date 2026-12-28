# Changelog Session 320 (2026-12-28)

> Die Körper von Violine, Viola und Kontrabass strahlen jetzt nach der Mitte der Aufnahmen ab (BO25 a). Im Programm ist der gestrichene Klang noch nicht zu hören.

## Geändert

- **BO25 a gebaut:** `violin_stoppani` und `viola` ab 350 Hz, der Kontrabass über alle Bänder (weiter außerhalb des Repos, BO16 a). Die Moden am Steg sind unverändert.
- `make_violin.py`, `figure_body.py`, `make_viola.py`, `make_double_bass.py`: Berichtigung je Band (`CORRECTION`), abgeglichen am ganzen Verlauf.
- Klangfarbe (BO3 a): 28 statt 11 von 48 Gruppen halten. Lautheit über den Umfang (BO2 a): weiter 5 von 12 Reihen.
- Der gestimmte Weg der Bogenstärke bleibt gleich; eine andere Abstrahlung braucht kein neues Stimmen.

## Entschieden

- **BO25-1 a:** `violin_levaggi` und `violin_klimke` bekommen je ihre eigene Berichtigung gegen dasselbe Soll. Noch nicht gebaut.

## Prüfung

- Bogen (Referenz) 12 / 12, Wächter der Körper und Saiten (Unit) 14 / 14, unter beiden Compilern. Kein voller Lauf: Es hat sich kein C++-Code geändert.

## Offen / Plan für die nächste Session

- BO25-1 a bauen, dann 36-8: der Kern in der App, zuerst die Skizze.
- Klang und Bogenwechsel sind nicht gehört.
