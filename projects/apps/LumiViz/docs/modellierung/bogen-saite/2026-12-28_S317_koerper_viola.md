# Körper der Viola (36-5): eine gemessene Viola mit geklärtem Bezug

> **Datum:** 2026-12-28 (Session 317, Opus 5.6)  
> **Stand:** entschieden (BO15 a) und gebaut: `viola.lvinstbody` aus `make_viola.py`  
> **Programme:** `proben/2026-12-28_S317_maestre_lesen.py`, `…_viola_fit.py`, `…_viola_optionen.py`, `…_viola_laufzeit.py`,
> `…_viola_leitwert.py`, `…_iowa_hochton.py`,
> `2026-12-27_S316_wolf.cpp` (neu mit wählbarem Instrument); Moden `proben/2026-12-28_S317_viola_moden.txt`

## 1 Fund

Maestre, Scavone & Smith 2013 (SMAC) messen in Abb. 4 die Stegadmittanz von Violine, Viola und Cello am selben Messplatz. bs22 hatte die
Viola verworfen, weil die Achse nur „Magnitude (dB)“ heißt und kein Bezug genannt ist. Die Abbildung ist aber eine Vektorgrafik mit Betrag, Phase und
Kohärenz, und der Bezug lässt sich an den beiden anderen Instrumenten prüfen. Mit 0 dB = 1 s/kg liegt

- die Violine von Maestre im Mittel 0,9 dB über unseren drei Violinen aus CNSM (280 Hz bis 4,5 kHz, je Band −2,1 bis +4,6 dB),
- das Cello von Maestre im Mittel 0,3 dB über dem von Mansour (110 Hz bis 4,5 kHz, je Band −1,2 bis +2,5 dB).

**Der Bezug ist also 1 s/kg**, auf rund 1 dB. Die Quelle sagt das nicht selbst. Von 110 Hz bis 6,3 kHz ist die Kohärenz der Viola im Median je Band
mindestens 0,995 und Re Y nirgends negativ. Unter 100 Hz liegen Moden der Halterung. Gemessen ist in Streichrichtung, mit gedämpften Saiten.

## 2 Moden

Fit wie an der Violine (`make_violin.py`), 110 Hz bis 6 kHz: 84 Moden, Fehler des Betrags je Band 0,27 bis 0,52 dB. Die stärkste Mode unter 700 Hz liegt
bei 452 Hz (Güte 17, 0,061 s/kg), der Steghügel um 2,2 kHz.

**Restlaufzeit.** Der Fit findet eine Laufzeit von −6 µs, an Violine (−6,1) und Cello (−6,5) derselben Abbildung ebenso: sie gehört zur Messkette, nicht zum
Instrument. Sie dreht die Phase bei 5,5 kHz um 12° und täuscht dort Verlust vor. Der mittlere Leitwert 5 bis 6 kHz ist wie abgelesen 0,0057 s/kg, ohne die Laufzeit
0,0019 s/kg, in den Moden 0,0018 s/kg. Mit Laufzeit null passt der Fit über 4,5 kHz schlechter (8,7 statt 3,7 %), darunter
gleich gut. Der Körper nimmt die Moden mit freier Laufzeit; unter 3 kHz macht das wenig aus.

## 3 Abstrahlung

Iowa Viola ff (schalltot, eine Stelle, alle Töne gefunden), Ecke abgetrennt wie am Cello, dB gegen 300 Hz bis 1,5 kHz:

| Band ab, Hz | 125 | 190 | 300 | 500 | 750 | 1000 | 1500 | 2000 | 2500 | 3000 | 4000 | 5000 | 6000 | 8000 | 10000 | 13000 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| ff | −21,4 | −1,8 | 1,6 | −0,1 | −2,7 | 1,3 | −0,8 | −1,1 | −0,3 | −5,3 | −9,0 | −11,5 | −13,3 | −15,1 | −13,9 | −13,7 |
| Fehler (Ziehung) | 1,8 | 0,9 | 0,5 | 0,6 | 0,6 | 0,4 | 0,8 | 0,7 | 0,7 | 1,0 | 1,0 | 1,1 | 1,1 | 1,3 | 1,4 | 1,5 |
| mf | −23,0 | −0,3 | 1,1 | 0,0 | −2,1 | 1,1 | −1,6 | −2,2 | −2,1 | −7,6 | −10,8 | −14,2 | −14,6 | −16,7 | −16,1 | −15,9 |

Es ist eine einzige Viola. Gegenprobe (nach dem Bau): der Schalldruck je Kraft an der Viola von Rau u. a. 2023 weicht um 4,0 dB davon ab (rms, 190 Hz bis 6 kHz), wie die Celli
dort vom Cello ([Bericht Kontrabass](2026-12-28_S317_koerper_kontrabass.md) §2).

## 4 Die möglichen Körper

Lautheit als Schätzung wie am Cello (Sägezahn gleicher Stegkraft, Tasten 48 bis 96, zwölf Ziehungen); Schwelle BO2 a 15 / 12 / 3 LU. Abklingen gegen
Percival 2013, zwei Violen, leere Saiten.

| | a: Viola von Maestre | b: Violine × 0,77 | b: Violine × 0,82 |
|---|---|---|---|
| Spanne, Mittel (von bis) | **10,7** (9,3–12,2) | 12,6 (11,0–13,5) | 12,7 (11,8–14,5) |
| größter Sprung | **8,3** (6,9–10,1) | 9,8 (8,1–11,5) | 10,2 (8,7–12,2) |
| mittlerer Sprung | **1,8** | 2,1 | 2,1 |
| Abklingrate, Rechnung / Messung | 0,80 | 1,52 | 1,19 |
| davon in Faktor 1,5 / 2 | 29 / 50 % | 29 / 46 % | 25 / 62 % |
| stärkste Mode unter 700 Hz | 452 Hz, 0,06 s/kg | 412 Hz, 0,23 s/kg | 439 Hz, 0,22 s/kg |
| Wolfton auf der C-Saite (hält bis 1,25 N nicht) | 440 Hz | 349 und 415 Hz | nicht gerechnet |
| auf der G-Saite | keiner | 349 Hz | nicht gerechnet |

Wolfton: β 0,1, 0,1 m/s, Halbtonschritte, Kräfte 0,2 bis 1,25 N. Bei 440 Hz auf der C-Saite greift der Spieler 21 Halbtöne über der leeren Saite; auf G, D und A
hält der Ton dort. Das Abklingen streut in der Messung selbst stark: die zwei Violen weichen je Teilton bis zum Faktor 2,6 voneinander ab.

Für die gezogenen Moden über 6 kHz stand in dieser Tabelle bei a noch der Leitwert wie abgelesen (0,0057 s/kg); gebaut ist er mit 0,0018 s/kg.

## 5 Entscheid und gebauter Körper

**BO15 a (Patrik, 2026-12-28):** Die Viola bekommt den Körper aus Maestre u. a. 2013, die Abstrahlung folgt Iowa im ff wie beim Cello (BO14 a).

- `make_viola.py` und `make_cello.py` rechnen über das gemeinsame `figure_body.py`; das Cello kommt damit gleich heraus (bis auf die Rechenzeit).
- Dazu eine stumme Mode bei 40 Hz (Güte 2, 0,31 kg) für die Viola, die sich im Halter als Ganzes bewegt, wie an der Violine.
- Lautheit am gebauten Körper 11,1 / 7,7 / 1,8 LU (Schwelle 15 / 12 / 3), engste Stelle der Energie mit 97 %.
- Wolfton am gebauten Körper auf C und G: nur A4 (440 Hz) auf der C-Saite, wie in §4. D und A sind nur mit den Moden aus §4 gerechnet.

## 6 Was offen bleibt

- Über 6 kHz ist der Steg nicht verwertet (Re Y wird ab 6,3 kHz stellenweise negativ), dort gezogene Moden wie an Violine und Cello.
- Die Viola ist laut Quelle von „decent quality“, sie stammt aus der Musikschule der McGill, ohne Name und Maß.
- Y_vv und Y_hv stehen in derselben Abbildung und sind nicht gelesen.
