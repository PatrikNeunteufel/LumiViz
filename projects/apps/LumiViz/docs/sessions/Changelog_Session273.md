# Changelog Session 273 (2026-12-14)

> Posaune und Trompete sind da: als gerechnete Instrumente mit Blasdruck als Expression, Fall, Doit, Growl, Legato,
> Vibrato und an der Posaune den Dämpfern Straight, Cup und Harmon mit Wah. Tasten, auf denen ein Instrument nicht spielt,
> sind im Creator und im Editor schraffiert. Das Alphorn folgt, sobald der Klang seines tiefen zweiten Naturtons geklärt ist.

## Neu

- **Posaune** (Conn 88H) und **Trompete** (B♭, drei Ventile) im Fenster *Instruments* unter *Wind*, mit Beispiel
  `brass_demo` (Jazz) und je einem Loop der Nuancen.
- **Nicht spielbare Tasten:** nennt der Kern eines Instruments seine spielbaren Tasten, zeigt der Creator ihre Zahl in der
  Kopfzeile und schraffiert die übrigen auf der Klaviatur (ein Klick dort bleibt still). Im Editor sind ihre Zeilen
  schraffiert; eine Note dort ist rot mit „!“ markiert, der Tooltip nennt die nächsten spielbaren Tasten. An der Posaune sind
  das die Tasten zwischen B♭1 und F2.

## Behoben

- Die Blechbläser klangen bei einer Ausgabe mit 44,1 kHz falsch (die Trompete sprach unter A4 nicht an); sie klingen jetzt
  bei jeder Rate wie bei 48 kHz.
- Dämpfer und Wah über die Spuren gingen beim Speichern und Laden eines Loops verloren (Cup und Harmon wurden zu Straight,
  ein halb offenes Wah zu offen oder zu); sie bleiben jetzt erhalten.

## Geändert

- Die Warnungen beim Bau der Tests unter Clang sind von rund 5000 auf einzelne gesunken.

Release-clang und Testing-MSVC: der enge Satz grün (Testing-MSVC 140 / 140 und 98 / 98). Kein voller Lauf.

## Offen / Plan für die nächste Session

1. Das Alphorn: zuerst drei Entscheide gemeinsam nachrechnen (Ausgang, Realteil, Form des Mundstücks), dann das Instrument,
   seine Loops und Hörproben.
2. Die Hörliste der Blechbläser mit dem Prüfwerkzeug prüfen, wenn das Archiv eingesteckt ist.
3. Nach dem 19.12.: Auftrag 54 und der Nachauftrag zu SPT-6c (Patrik startet).
