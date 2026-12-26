# Changelog Session 308 (2026-12-23 bis 2026-12-25)

> LumiViz spricht Deutsch und Englisch, und der Code ist jetzt durchgehend englisch.

## Neu

- **Sprache der Oberfläche einstellbar:** Deutsch (Vorgabe) oder Englisch, in den Einstellungen; der Wechsel wirkt nach einem Neustart.
  Übersetzt sind Menüs, Panels, Feldhilfen, Hilfeseiten der Skripte und die Beschreibungen der mitgelieferten Instrumente und Kits. Das
  Handbuch nennt die deutschen Namen.
- **Startmenüs für die Standalones:** `Start_AvsStandalone.bat` und `Start_MilkdropStandalone.bat` liegen nach dem Bau neben der Exe, dazu
  eine Anleitung. `AvsStandalone` nimmt ohne Angabe die Beispiele aus `asset/examples`.

## Geändert

- **Code auf Englisch:** Dateinamen, Bezeichner, Kommentare, Testnamen und Meldungen im Log. Dateiformate behalten ihre Schlüssel, alte
  Einstellungen werden beim ersten Start übernommen.
- **Umgebungsvariablen umbenannt**, die alten Namen wirken nicht mehr: [Zuordnung](../core-services/Englische_Codebasis_Variablen.md).
- `master` ist auf GitHub geschützt (Regel `protect master`): kein Löschen, kein Force-Push. Die Pflicht zum Pull Request galt nur für die Zeit
  der Cloud-Sitzung; seit PM1 a (2026-12-25) ist der direkte Push erlaubt.

## Prüfung

- Neu: Windows-Lauf auf GitHub Actions für Branches unter `english/`, Prüfwerkzeuge unter `tools/lang/` (Namen, Texte, Schnappschuss der
  Oberfläche, Bilder, erzeugte Dateien) mit Referenz von vor der Umstellung.
- Letzter voller Lauf auf GitHub (`6abc69ce`): 2263 Fälle, dieselben 9 rot wie vorher; Oberfläche (71 211 Zeilen), 1240 Bilder und 71 Skripte
  ohne ungewollten Unterschied.
- **Nicht geprüft:** Release-clang und Debug, Ton, echte Grafikkarte, Aussehen der deutschen Oberfläche, Neustart nach dem Sprachwechsel,
  `tools/AvsRef` und `tools/MilkdropRef`, die Startmenüs unter Windows. Gemergt wurde vor dieser Abnahme.

## Doku

- [Plan](../core-services/Englische_Codebasis_Plan.md), [Glossar](../core-services/Englische_Codebasis_Glossar.md),
  [Bericht](../core-services/Englische_Codebasis_Bericht.md), [Journal](../core-services/Englische_Codebasis_Journal.md),
  [Sichttest-Liste zur Sprachwahl](../ui/Sichttest_Sprachwahl.md).

## Offen / Plan für die nächste Session

- Abnahme auf Patriks Rechner nach Plan §7, danach weiter mit 31i (Hörtest `fluegel_31i_bespannt`).
