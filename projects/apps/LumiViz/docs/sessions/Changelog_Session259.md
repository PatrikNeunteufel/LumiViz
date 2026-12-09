# Changelog Session 259 (2026-12-09 bis 2026-12-10)

> Fauré *Impromptu* op. 86 spielt jetzt ganz auf der Konzertharfe, mit Pedalwechseln, Flageoletts und klingenden Saiten.
> Sanduhr und Freeze nehmen dieselben Klänge wie der Spieler, auch an Gitarre, Laute und Oud und bei Stücken, die den
> Tonspeicher übersteigen. Die Touchia für die Oud ist als Daten übertragen.

## Neu

- Beispiel `full/impromptu_op86_demo` (Fauré, *Impromptu* op. 86, Durand 1904) auf `concert_harp`: 207 Takte, Pedal-Spur
  mit den gedruckten und den ergänzten Wechseln, *Let ring* an jeder Note, Flageoletts klingend, ♩ = 76.
- Die Harfe spielt Flageoletts (Teilton 2 auf der Saite eine Oktave tiefer) und *Let ring* bis zum nächsten Zupf
  derselben Saite oder zum Wechsel ihres Pedals.
- Die Sanduhr zeigt eine Schätzung mit „~“, solange noch nicht jeder Klang eines Clips gemessen ist.
- Daten der *Touchiat Remel Maïa* (Yafil Nr. 23) für die Oud, mit Begleitrhythmus (noch kein Loop).

## Geändert

- Ein eingefrorener, gebouncter oder exportierter Clip mit Saiten klingt wie live: seine Saiten werden dort abgedämpft,
  wo der Loop sie abdämpft, statt über die Naht zu klingen.
- Die gemessene Rechenzeit eines Klangs bleibt, auch wenn der Tonspeicher den Klang verwirft; ein Klang, den der Spieler
  noch hält, wird für Freeze geholt statt neu gerechnet.
- Die Stärken der Harfe folgen der gemessenen Lautheit der Konzertharfe (f gegen mf 6,2 LU); die leisen Stellen im
  Fauré sind 2,4 dB lauter als zuvor.
- Behoben: Das Laden des Harfen-Demos hing über 20 s.
- Bibliothek `InstrumentModels` 0.36.0.

## Befunde

- Joplins eigene Rolle des *Maple Leaf Rag* läuft bei ♩ ≈ 122, die QRS-Rolle des *Entertainer* bei ♩ ≈ 106 (Konvention
  der Rollenscans geklärt).
- Eine arabische Oud wird gewöhnlich bis zur Quinte über der leeren Saite gegriffen, von Virtuosen bis an die Rosette.
