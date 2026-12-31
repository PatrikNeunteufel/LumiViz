# Klasse 8, Rohrblatt: Teilplan des Kerns (37-7)

> **Sitzung:** S326 (2026-12-30), Opus 5.6; Vorlage zu Schritt 37-7 des Teilplans 37.  
> **Stand:** entschieden (Patrik S326: RO17 a, RO19 a, RO20 a, RO21 a; RO18 a abgelöst); 37-7a ([Bericht](2026-12-30_S326_rohr_je_griff.md)), 37-7b ([Bericht](2026-12-30_S326_blatt_zeitschritt.md)), 37-7c ([Bericht](2026-12-30_S326_klangfarbe_ansatz.md)), 37-7d ([Bericht](2026-12-30_S326_kern_reedpipe.md)) 37-7e ([Bericht](2026-12-30_S326_schwankung_atem.md)), 37-7f und 37-7g ([Bericht](2026-12-31_S326_stimmer.md)) erledigt.

## Entscheide

- **RO17 a, Name:** Der Kern heißt `reedPipe`, angezeigt als „Reed pipe“. Verworfen: `beatingReed` („beating“ heißt im Code schon Schwebung), `caneReed`.
- **RO20 a, Rate (löst RO18 a ab):** Der Kern rechnet fest bei 96 kHz, die App setzt den Ton mit dem `Resampler` um (`CoreInfo::fixedRate`, wie RU1 a). Kippt, wenn der
  fertige Kern mit laufender Anregung und Atemgeräusch über 4,6 % der Echtzeit braucht und sich das nicht einsparen lässt.
  Gebaut in 37-7d: Der Kern setzt selbst um, weil die App `fixedRate` nur bei Kernen am Steg beachtet; gemessen höchstens 4,3 %.
- **RO21 a, weicher Ansatz:** Zunge in der Stärke p, Druck und Lippe wachsen in 60 ms zur Zielstärke ([Bericht zu 37-7c §5](2026-12-30_S326_klangfarbe_ansatz.md), dort der Kipppunkt).
- **RO18 a, abgelöst:** Der Kern rechnet fest bei 48 kHz, die App setzt den Ton mit dem `Resampler` um (`CoreInfo::fixedRate`, wie RU1 a). Kippt, wenn das harte Schließen des
  Blatts bei 48 kHz hörbare Spiegelungen erzeugt; geprüft in 37-7b: **der Kipppunkt ist erreicht**
  ([Bericht §4](2026-12-30_S326_blatt_zeitschritt.md)), deshalb RO20 a.
- **RO19 a, Schnittfolge:** wie unten, die Klangfarbe vor dem Stimmer. Kippt auf 37-7c nach dem Stimmer, wenn 37-7c ohne belegte Ursache endet.

## 1. Schnittfolge

| Schritt | Umfang | fertig, wenn |
|---|---|---|
| 37-7a | **Rohr:** Reflexion je Griff mit der Masse des Kegels (RO13 a), geteiltes Rohr mit Strahlverlust (RO15 a), Filter der Abstrahlung; Registerlöcher des Fagotts (RO16 a) und Rohrkanäle in `woodwind/Bores`. Gerechnet werden nur die gespielten Griffe, einmal je Griff | Impedanz wie die ganze Bohrung, passiv, Töne wie in den Proben. **Haltepunkt**, wenn ein Loop länger als 3 s auf den ersten Ton wartet |
| 37-7b | **Blatt und Zeitschritt:** Einzel- und Doppelrohrblatt, Anschlag an der Bahn implizit, Zungenstoß; Skalarprodukte mit AVX, der Ausgang blockweise über die FFT (das Fagott braucht ohne Blatt schon 4,2 %) | alle 940 Töne aus 37-5 und 37-6 im selben Register wie in der Probe (bekannt: Oboe D5 und Fagott C3 im pp am Rand, 37-7a §4); höchstens 4,6 % der Echtzeit |
| 37-7c | **Offene Ursachen am gebauten Zeitschritt:** Klangfarbe (zweites Register aller Kegel, H1 des Fagotts, Alt im pp), gemessen an 16 Hörorten; Ansatz mit dem Atem | Ursache belegt und behoben, oder bekannte Abweichung mit Wert. **Haltepunkt** |
| 37-7d | **Kern:** Tafel mit Quellen je Wert, Vorlagen der sechs Instrumente, laufende Anregung (*expression*, *breath*, *lip*, *pitch*, *vibrato*) | Fabrik nimmt den Kern an; jede Linie ändert den Ton wie gemeint; Stufe und Dynamik nach RO14 a |
| 37-7e | **Schwankung und Atemgeräusch**, an TinySOL und Iowa gemessen, mit der Messkette des Blechs | Streuung von Tonhöhe und Pegel und der Rauschanteil je Stärke wie gemessen |
| 37-7f | **Stimmer** in `InstrumentMeasure`: Lippe und Druck je Taste, Start mit den Kurven aus 37-5 und 37-6; Wächter „jede Taste spielt ihr Register“, Abdrücke, Messfall | alle Schwellen aus 37-1 am Kern, Rest als bekannte Abweichung mit Wert |
| 37-7g | **Abschluss:** Ausgabe bei 44,1 / 48 / 96 kHz, eng unter beiden Compilern, Modul-Doku, Journal, Quellpaket | Prüfungen grün |

Legato, Triller und die übrigen Spielweisen bleiben bei 37-8.

## 2. Messung zu RO18: andere Rate, gleiche Lippen

Die Lippen aus 37-5 und 37-6 sind bei 48 kHz gesucht. Dieselben Lippen, die Filter je Rate neu gerechnet (2048 Takte, bei 96 kHz 4096); Töne im Register:

| | Töne | 48 kHz | 44,1 kHz | 96 kHz |
|---|---|---|---|---|
| Klarinette | 165 | 165 | 165 | 165 |
| Sopran | 160 | 160 | 160 | 160 |
| Alt | 160 | 160 | 160 | 160 |
| Tenor | 160 | 159 | 158 | 159 |
| Oboe | 135 | 135 | 135 | 132 |
| Fagott | 160 | 160 | 158 | 159 |
| **zusammen** | **940** | **939** | **936** | **933** |

- Im Median ändert sich fast nichts (höchstens 0,5 Cent und 0,09 LU). Einzelne Töne springen: bis 74 Cent und 4,7 LU.
- Aufwand je Sekunde Ton bei 96 kHz: das Vierfache (doppelte Rate, doppelt lange Filter). Aus 1,5 % (ganzes Rohr) und 2,5 % (geteiltes) bei 48 kHz werden
  damit rund 6 und 10 % der Echtzeit, über der Grenze von 4,6 %. Das ist gerechnet, nicht gemessen;
  seit 37-7b (Filter in Blöcken) sind es gemessen höchstens 4,2 %.
