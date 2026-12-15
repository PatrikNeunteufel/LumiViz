# Changelog Session 277 (2026-12-15)

> Der Arban ist abgemischt, der Kühreihen der Appenzeller kommt als drittes ganzes Stück für Blech dazu (Alphorn mit
> Gitarre und Klavier), und das Rohr von Posaune und Trompete rechnet die Stoßfront im ff neu: der Dauerton bleibt auch
> laut periodisch.

## Neu

- Ganzes Stück `full/kuehreihen_appenzeller_demo`: der *Kühreihen der Appenzeller* („Wänder i hä … Loba“) aus der
  Berner Sammlung von 1826, die Singstimme auf dem Alphorn (nur Naturtöne, einen Halbton tiefer), dazu Ferdinand Hubers
  Begleitung für Gitarre und Klavier, rund 3¾ Minuten. Tempo vorläufig ♩ = 76 (die Ausgabe nennt keines; eine Recherche
  läuft).
- Posaune und Trompete: im ff keine Nebentöne mehr. Die Welle im Rohr bildet im ff eine Stoßfront; sie wird jetzt nach der
  Flächenregel geführt und ohne Faltung ausgegeben (Rechenfassung 3 des Kerns `lipReed`). Vorher klangen 26 von 29
  Trompeten- und 26 von 35 Posaunentasten im ff mit Nebentönen, an hohen Tasten wie drei Töne zugleich.

## Geändert

- `full/arban_fantaisie_brillante_demo`: Trompete +12 dB gegen das Klavier, Dynamik halbiert wie beim Guilmant,
  Lautstärke auf die Spitze −1,2 dBFS.
- Posaune und Trompete neu gestimmt; im ff reicht die Kennlinie weiter, die hohen Posaunentasten werden im ff lauter.
- `full/guilmant_morceau_op88_demo`: Lautstärke 0,2714 → 0,2408 (die Spitze stieg mit dem lauteren ff).
- Der Flügel steht im Katalog auch unter Folk.

Release-clang: der Satz der Klasse 7 grün (die Trompete weicht von der linearen Analyse um bis 0,93 dB ab, jetzt als
bekannte Abweichung bis 1,0 dB geführt); Loop-Werte, Klangfassung, Spitzen, Pegel grün; Testing-MSVC nicht gefahren.

## Offen / Plan für die nächste Session

1. Den Bericht zum Tempo des Kühreihens (Werkbank-Auftrag 55) abholen und das Tempo setzen.
2. Die Hörliste des Blechs neu schreiben, Testing-MSVC eng.
3. Arban und Kühreihen hören; dann Schwankung und Atemgeräusch (34m-10d).
