# Changelog Session 280 (2026-12-17)

> Zwei Kanäle im Kühreihen waren still, weil ein Griff am Clip unbemerkt die Expression auf 0 setzte — die Kurven am
> Clip bearbeitet man jetzt in einer eigenen Überlagerung. Und das Blech hat zwei neue Spuren: *breath* für den Atem,
> *lip* für die Lippe.

## Neu

- **Überlagerung Expression im Loop-Panel:** Taste **E**, der Knopf *Expression* links oben oder Rechtsklick auf einen
  Clip → *Edit expression (E)*. Darin zeigen alle Clips ihre Kurve; ein Klick irgendwo im Clip setzt einen Punkt, ein
  Doppelklick löscht ihn, das Menü bietet *Delete point* und *Clear expression*. Clips lassen sich dort weder
  verschieben noch markieren. **E**, der Knopf oder **Esc** führt zurück.
- **„· silent“** am Namen eines Clips, dessen Expression über die ganze Länge 0 ist.
- **Spuren *breath* und *lip* an Posaune, Trompete und Alphorn:** *breath* führt den Atem (die Stärke ist Anschlag ×
  Expression × Atem), *lip* zieht die Lippe in Cent gegen ihre gestimmte Frequenz — der Zug der Posaune folgt ihr nicht.
  Im Instrument-Editor unter *Lanes* zu finden; ohne Punkte klingt alles wie vorher.

## Geändert

- Ohne Überlagerung verschiebt ein Zug am Clip immer den Clip; bis dahin setzte ein Druck nahe der Oberkante des
  markierten Clips einen Expression-Punkt.
- Ein Klick in eine leere Spur des Kerns (*breath*, *lip*, auch *mute*, *wah*) setzt jetzt einen Punkt; bei *mute* und
  *wah* ging das vorher nicht.
- Loop-Dateien in Fassung 21 (die neuen Spuren stehen unter `lines`); ältere Dateien lesen sich wie bisher.

Release-clang und Testing-MSVC über die Leser der geänderten Stellen grün; doctest zählt 2097 Fälle.

## Offen / Plan für die nächste Session

1. Recherche zu Luftfluss je Ton und Stärke, Lungenvolumen und Atemstellen am Blech — in der Sitzung selbst (der Auftrag
   an die Werkbank ist zurückgezogen).
2. Die Hörliste des Blechs, Arban und Kühreihen hören; *breath* und *lip* im Editor ausprobieren.
