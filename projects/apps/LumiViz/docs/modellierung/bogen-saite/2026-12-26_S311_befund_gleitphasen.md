# Befund: die Vorlage der Bogen-Saite spielt oft keine Helmholtz-Bewegung

> **Sitzung:** S311 (2026-12-26), Opus 5.6; Grundlage für den Teilplan der Stufe 36.  
> **Zweck:** Punkt 1 der Prüfliste aus dem Werkbank-Bericht
> [bs11](recherche/2026-12-26_S311_grundlagen_werkbank_bs11.md): bestätigt sich das Doppelgleiten am C++-Kern?  
> **Programm:** [proben/2026-12-26_S311_gleitphasen.cpp](proben/2026-12-26_S311_gleitphasen.cpp), gebaut mit
> [proben/2026-12-26_S311_gleitphasen_bau.bat](proben/2026-12-26_S311_gleitphasen_bau.bat).  
> **Rohausgaben:** `proben/2026-12-26_S311_gleitphasen_tasten.txt` und `…_fenster.txt`.  
> **Bezug:** Lautheit, Tonhöhe und Rechenzeit derselben Vorlage in
> [2026-12-26_S311_befund_fuenf_vorlagen.md](../anbindung-ic/2026-12-26_S311_befund_fuenf_vorlagen.md).

Eine gestrichene Saite gleitet im normalen Ton **einmal je Periode** (Helmholtz-Bewegung). Gleitet sie öfter, klingt der Ton
dünner; am Instrument heißt das zu wenig Bogenkraft. Die Vorlage selbst ist unverändert: Die Probe zählt am Aufruf der
Reibung mit, wann die Saite gleitet. Gewertet ist die zweite Hälfte des Tons.

## Wie viele Tasten Helmholtz spielen

Kraft wie in der Vorlage, je Taste bei Expression 0 / 0,5 / 1 (0,9 bis 1,1 Gleitphasen je Periode, höchstens 50 Cent daneben):

| Instrument | Expression 0 | 0,5 | 1 |
|---|---|---|---|
| Violine | 30 von 42 | 22 | 20 |
| Viola | 27 von 41 | 18 | 17 |
| Cello | 22 von 46 | 20 | 19 |
| Kontrabass | 14 von 40 | 15 | 16 |

Zusammen 240 von 507 Tönen, 47 %. Die Tonhöhe stimmt trotzdem fast überall, deshalb fiel es im Befund der fünf Vorlagen nur
am Haftanteil auf. **Ursache:** Der Stimmer der Vorlage lässt jeden Ton gelten, der mehr als die Hälfte der Zeit haftet.

## Welche Kraft Helmholtz verlangt

Leere Saiten, Kraftreihe 0,05 bis 16 N im Raster 2^(1/4). Bereich je Instrument über die vier Saiten:

| Instrument | Expression 0 | 0,5 | 1 |
|---|---|---|---|
| Violine | 0,10 bis 0,67 N | 0,34 bis 1,13 N | 0,57 bis 2,69 N |
| Viola | 0,12 bis 0,95 N | 0,28 bis 1,60 N | 0,57 bis 3,20 N |
| Cello | 0,48 bis 2,69 N | 1,13 bis 5,38 N | 1,90 bis 5,38 N, C-Saite kein Fenster |
| Kontrabass | 1,90 bis 5,38 N, E-Saite kein brauchbares Fenster | 2,69 bis 7,61 N, E-Saite keins | 5,38 bis 12,80 N, E- und A-Saite keins |

- **In der Mitte des Fensters** haftet die Saite 86 bis 92 % der Periode und ist 1 bis 7 Cent zu tief. Der Pegel liegt an
  Violine, Viola und Cello bis 7 dB über heute, am Kontrabass bis 14 dB.
- **Violine:** Die nötigen Kräfte passen zum gemessenen Spielbereich von 0,5 N (piano) bis 2 N (forte; Askenfelt 1988, S. 9).
- **Cello und Kontrabass:** Bei Expression 1 fehlt an drei Saiten das Fenster. Ein besserer Stimmer allein genügt also nicht.
- **Die untere Grenze wächst mit der Bogengeschwindigkeit,** an der G-Saite der Violine von 0,40 auf 1,35 N. Gemessen hängt sie
  zwischen 5 und 20 cm/s nicht daran (Schoonderwaldt u. a. 2008, S. 619, Violine D und Monochord). Unsere Reihe geht bis
  40 cm/s, der Vergleich gilt also nur für den unteren Teil.

## Was der Saite der Vorlage fehlt

Galluzzo u. a. 2017 rechnen dieselbe Reibkurve mit einer vollständigeren Saite (Tab. 1, S. 5): Torsion (1,8 kg/s, 758 m/s,
Güte 45), Biegesteife und Verlust nach drei Beiwerten. Die Vorlage hat keins davon. Ohne Torsion fällt in ihrer Rechnung der Ansatz
aus der Reihe (S. 12, Abb. 12e). Auch mit vollständiger Saite trifft die klassische Reibkurve die Messung schlecht; die
rekonstruierte Kurve und das thermische Modell treffen sie besser (S. 8). **Saite und Reibung sind also getrennt zu prüfen, die
Saite zuerst.**

## Reichweite

Ein Ansatz (50 ms Rampe), ein Bogenort je Instrument, Töne von 1 bis 1,6 s. Einschwingen länger als die halbe Tondauer zählt als
„kein Helmholtz“. Phasen kürzer als 1 % der Periode sind nicht gezählt.
