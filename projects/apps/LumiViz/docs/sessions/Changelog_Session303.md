# Changelog Session 303 (2026-12-22)

> Der Flügel hat jetzt eine Mechanik: Im Loop klingen leise das Loslassen der Tasten und das Sustain-Pedal.

## Neu

- **Geräusche der Mechanik** (31f, GR2 a) an `grand_piano`, `grand_piano_glass` und `grand_piano_glass_thin`: das Loslassen jeder Taste,
  Treten und Loslassen des Sustain-Pedals, aufgenommen an einem Konzertflügel (*Salamander Grand Piano V3*, Alexander Holm, CC BY 3.0).
- Haken ***Mechanical noises*** im Instrument-Creator: abschalten, oder an einem anderen Instrument mit Sustain-Pedal einschalten.

## Geändert

- `.lvinst` Fassung 25: der Block `keyboard` trägt `noises` (`none`, `grand`). Eine ältere Datei liest sich ohne Geräusche.
- 92 Klänge unter `asset/loop/samples/noises` gehen mit (7,5 MB).

## Doku

- Benutzerhandbuch 1.218.0, Spielweisen_Konzept 0.143.0, Offene_Punkte 1.562.0, `THIRD_PARTY_NOTICES.md`, `samples/CREDITS.md`,
  `asset/loop/README.md`, Befund zu den Geräuschen ergänzt, Index der Hörproben.

## Tests

- 7 neue Fälle (2205, `test_LoopGeraeusche`). Die Leser des Geänderten unter Release-clang und Testing-MSVC grün. Kein voller Lauf.

## Offen / Plan für die nächste Session

- 31g: Anzeige der Stimmen, Register des Cembalos als Spur; 31f: halbes Pedal; 31h: Abschluss mit Hörproben und vollem Lauf.
- Im Programm hören: die Geräusche.
