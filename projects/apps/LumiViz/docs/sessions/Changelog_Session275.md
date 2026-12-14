# Changelog Session 275 (2026-12-14)

> Die Hörliste der Blechbläser hat jetzt das Alphorn. Beim Hören fiel auf, dass Trompete und Posaune im Fortissimo nicht
> sauber schwingen — neben jedem Ton klingen zwei Nebentöne mit, „wie ein Klavier“. Die Ursache ist gefunden und die
> Abhilfe entschieden, aber noch nicht gebaut. Für jedes Blechinstrument ist ein ganzes Stück ausgewählt.

## Neu

- Hörliste `blech_34m` mit dem Alphorn (50 Klänge, im Hörtest-Werkzeug gültig).
- Ein Wächter in den Tests hält fest, welche Töne von Trompete und Posaune im Fortissimo nicht periodisch schwingen
  (62 Fälle) — so fällt jede Änderung daran auf.
- Ausgewählt und am Notenbild geprüft: Arban *Fantaisie brillante* (Trompete), Guilmant *Morceau symphonique*
  (Posaune), der *Kühreihen der Appenzeller* aus der Berner Sammlung von 1826 (Alphorn, nur Naturtöne). Noch nicht
  übertragen.

## Geändert

- Am Klang nichts. Die Abhilfe für das Fortissimo (die Stoßfront im Rohr wird richtig gerechnet) und natürliche
  Schwankungen und Atemgeräusch kommen in den nächsten Schritten; dazu später eigene Spuren *Atem* und *Lippe* mit einer
  Vorbelegung aus den Noten.

Release-clang: der neue Wächter grün, rot an einer absichtlich verfälschten Datei. Testing-MSVC und ein voller Lauf
stehen bis nach dem Umbau aus.

## Offen / Plan für die nächste Session

1. Die drei ganzen Stücke übertragen (Guilmant, Arban, Kühreihen), fehlende Spielweisen notieren.
2. Die Stoßfront im Rohr nach der Herleitung umbauen, alle drei Blechinstrumente neu stimmen, Hörliste neu.
3. Schwankung und Atemgeräusch an Aufnahmen der TU Berlin messen, dann im Modell bauen.
