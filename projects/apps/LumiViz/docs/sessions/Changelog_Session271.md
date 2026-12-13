# Changelog Session 271 (2026-12-13)

> Die Blechbläser spielen jetzt so, wie man sie im Loop führt: lauter und leiser über den gehaltenen Ton, mit Fall, Doit,
> Growl, Dämpfer und Wah-Wah, und der Ton setzt so schnell ein, wie Messungen an Bläsern es zeigen. Im Programm gibt es
> Posaune, Trompete und Alphorn noch nicht; sie kommen mit den Instrumentdateien.

## Neu (im Rechenkern und im Editor, die Instrumente noch nicht im Programm)

- Expression, Pitch, Vibrato und die Hand am Dämpfer (Wah-Wah) wirken über die ganze Dauer des Tons; bei Expression
  folgen Blasdruck und Lippe, bei Pitch an der Posaune der Zug.
- Fall, Doit und Growl sind Spielweisen der Note: Haken im Kontextmenü des Editors, Kürzel „↘“, „↗“, „Gr“ an der Note.
- Der Dämpfer ist eine Spur `mute` mit Stufen und Namen (Open, Straight, Cup, Harmon); die Hand am Dämpfer eine Spur
  `wah` von 0 (zu) bis 1 (offen). Der Editor bietet beide an und zeichnet sie als Stufen.
- Der Tonbeginn: der Druck springt beim Lösen der Zunge in 1 ms, die Lippe beginnt auf ihrer vollen Öffnung — der Ton
  steht nach 9–35 Perioden statt nach 62–509 (gemessen an Bläsern: rund 7 Perioden; im pp bleibt das Modell 2- bis
  4-mal langsamer).
- Jede Taste klingt nach dem Loslassen so lange aus, wie sie tatsächlich klingt (gestimmt je Taste, 0,1–1 s).

## Geändert

- Schalter-Spuren erreichen Kerne mit dauernder Anregung (Blech, Zunge) jetzt über die Zeit, nicht nur am Anschlag —
  auch ein Balgwechsel der Zunge mitten in einer Note kommt an. An der Harfe und an allen mitgelieferten Loops ändert
  sich nichts.

Release-clang: der enge Satz 70 / 70 (mit `Loop Werte`, `Klangfassung`), die Leser der Tonnamen, die Editor-Fälle grün.
Testing-MSVC nicht gebaut. Kein voller Lauf.

## Offen / Plan für die nächste Session

1. Die Anschlagstufe am Blech (Stufe → Stärke) nachrechnen und vorlegen; bis dahin wirkt sie nicht.
2. Testing-MSVC bauen, den engen Satz fahren; Modul-Doku, Journal.
3. Bericht 42 der Werkbank (Alphorn) abholen.
4. Nach dem 19.12.: Auftrag 54 und der Nachauftrag zu SPT-6c (Patrik startet).
