# Changelog Session 272 (2026-12-14)

> Die Lautstärke einer Note wirkt jetzt auch an den Blechbläsern: eine leisere Note wird leiser geblasen und klingt
> dadurch auch weicher. Unter dem leisesten Ton, den eine Taste hergibt, wird sie nur noch leiser gestellt. Dasselbe gilt
> jetzt auch an Akkordeon, Harmonium, Melodica und Mundharmonika. Posaune, Trompete und Alphorn gibt es im Programm noch
> nicht; sie kommen mit den Instrumentdateien.

## Neu (im Rechenkern, die Blechbläser noch nicht im Programm)

- Die Anschlagstufe einer Note setzt am Blech die Stärke des Blasens, je Taste so gestimmt, dass eine Note bei −x dB im
  gehaltenen Ton x dB leiser klingt (auf 0,04 dB nachgemessen).

## Geändert

- Unter der Dynamik einer Taste — leiser, als das Instrument blasen kann — wird die Note leiser gestellt statt wie pp zu
  klingen; das gilt für Blech und Zunge gleich. An den mitgelieferten Zungen-Loops ändern sich Akkordeon, Mundharmonika und
  Melodica um höchstens 0,12 % der Summe, die Spitzen bleiben.
- Ein Crescendo am Blech kostet so wenig Rechenzeit wie ein gehaltener Ton (vorher rund das Vierfache); der Ton ist Bit für
  Bit derselbe.

Release-clang und Testing-MSVC: der enge Satz grün (Testing-MSVC 113 / 113). Kein voller Lauf.

## Offen / Plan für die nächste Session

1. 34m-9: die Instrumentdateien von Posaune, Trompete und Alphorn — zuerst die Skizze für die nicht spielbaren Tasten des
   Alphorns.
2. Bericht 42 der Werkbank (Alphorn) abholen.
3. Nach dem 19.12.: Auftrag 54 und der Nachauftrag zu SPT-6c (Patrik startet).
