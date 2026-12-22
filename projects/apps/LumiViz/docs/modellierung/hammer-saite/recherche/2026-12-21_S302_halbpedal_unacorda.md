# Dämpfer in Teilstellung und Una corda (31f-1)

> **Auftrag:** UF10 a, UF11 a (`docs/audio/Spielweisen_Konzept.md` §4.1), Stufe 31f-1  
> **Datum:** 2026-12-21 (Session 302, Agent, Opus 5.5)  
> **Reichweite:** 2 Websuchen, 3 PDFs geladen und gelesen (Textebene; bei Stulov u. a. Seite 1232 auch als Bild), 1 Abfrage bei OpenAlex, dazu die Funde zu *una corda* in den eigenen Berichten (S155). Nicht erreicht: der Volltext von Lehtonen u. a. 2009 (bezahlt, laut OpenAlex keine freie Fassung).

## 1. Dämpfer in Teilstellung (*part-pedaling*)

| Angabe | Quelle | Belegkraft |
|---|---|---|
| Der Ton zerfällt in drei Abschnitte: freie Schwingung, Berührung von Dämpfer und Saite, wieder freie Schwingung. „During the damper-string interaction, the piano tone decay is rapid …“, danach schwingt die Saite „freely with a lower decay rate“ weiter | Lehtonen, Askenfelt, Välimäki 2009, JASA 126(2), EL49–EL54, doi 10.1121/1.3162438 | gemessen; nur die Zusammenfassung gelesen (Wortlaut aus dem Datensatz bei OpenAlex) |
| Der Dämpfer begrenzt die Auslenkung der Saite, nichtlinear: unter dem Dämpfer ist sie nie größer als seine Höhe über der Saite | Stulov, Välimäki, Lehtonen 2012, Acoustics 2012 Nantes, S. 1231, HAL hal-00810856 | Modell, an Aufnahmen verglichen; gelesen |
| G3 (196,4 Hz), Saite 878 mm, Dämpfer 113–184 mm vom Agraffenende; Höhe 0,005 mm = ohne Pedal, 0,1 mm = Teilstellung | ebenda, S. 1232 | von den Autoren in der Simulation gesetzt, nicht gemessen |
| Nach der Berührung liegen die Teiltöne „slightly lower“ als mit ganzem Pedal; der achte gewinnt Energie (von tiefen zu hohen Teiltönen) | ebenda, S. 1232 | Simulation und Aufnahme (Abb. 4, 5) |
| Aufnahme G3 in Teilstellung (Abb. 2 b), losgelassen bei 1 s: Spitze rund 0,10 vor dem Loslassen, rund 0,03 bei 1,2–1,3 s, rund 0,012 bei 2 s, also etwa −10 dB und −18 dB | ebenda, S. 1232, **von mir am Bild abgelesen, ± 3 dB** | gemessen, grobe Ablesung |

**Nicht gefunden:** der Zusammenhang zwischen dem Weg des Pedals und der Höhe des Dämpfers.

**Folge für UF10 a:** Es gibt eine Quelle, und sie widerspricht der vorläufigen Regel. Diese ließe die Abklingzeit mit der Stufe des Pedals logarithmisch von gedämpft zu frei gehen. Gemessen ist kein mittleres Abklingen, sondern ein schneller Abfall auf einen Rest, der danach frei weiterklingt.

### Gegenprobe am Modell

Prototyp auf dem Kern `hammerString`: G3, Stufe −8, 1 s gehalten, ohne Längskraft. Pegel in dB gegen 0,8–1,0 s.

| Fassung | 1,05–1,1 s | 1,2–1,3 s | 1,9–2,0 s | 2,9–3,0 s |
|---|---|---|---|---|
| Aufnahme Abb. 2 b (abgelesen, ± 3 dB) | — | −10 | −18 | — |
| Pedal ganz | −2,6 | −3,5 | −8,2 | −10,1 |
| ohne Pedal | −12,1 | −35,6 | < −200 | < −200 |
| logarithmisch, Pedal 0,25 | −7,7 | −19,6 | −65,8 | < −200 |
| logarithmisch, Pedal 0,5 | −5,1 | −10,6 | −30,9 | −61,3 |
| logarithmisch, Pedal 0,75 | −3,5 | −6,0 | −15,3 | −26,9 |
| Auslenkung begrenzt (Kontakt), H 0,002 mm | −11,3 | −10,3 | −21,6 | −21,7 |
| Auslenkung begrenzt (Kontakt), H 0,005 mm | −10,5 | −8,9 | −14,7 | −16,3 |
| Auslenkung begrenzt (Kontakt), H 0,02 mm | −4,8 | −4,4 | −9,1 | −11,7 |
| gedämpft bis zur Grenze H, dann frei, H 0,005 mm | −12,1 | −31,8 | −37,7 | −39,4 |
| gedämpft bis zur Grenze H, dann frei, H 0,02 mm | −12,1 | −20,8 | −26,3 | −28,0 |

- Nur der Kontakt trifft beide abgelesenen Werte im Rahmen der Ablesung (H zwischen 0,002 und 0,005 mm). Die logarithmische Regel trifft mit 0,5 den ersten und verfehlt den zweiten um rund 13 dB; mit 0,75 ist es umgekehrt nicht besser (−6 statt −10 dB, dann −15 dB).
- **Offen am Prototyp:** Die Höhen liegen weit unter den 0,1 mm von Stulov u. a.; ab rund 0,03 mm berührt der Dämpfer die Saite im Modell nicht mehr. Der Grund ist nicht geklärt. Feder (2 · 10⁴ N/m) und Reibung (3 N·s/m) des Dämpfers sind von mir gesetzt, ohne Quelle. Der Kontakt allein geht bei H gegen 0 nicht in den Dämpfer ohne Pedal über.

## 2. Filz bei Una corda

| Angabe | Quelle | Belegkraft |
|---|---|---|
| Der Hammer trifft die übrigen Saiten „on its softer less used surface“ | ICA 2019 Aachen, Beitrag 001474, S. 7534 (Flügel Ant. Petrof AP275, 88 Tasten im reflexionsarmen Raum) | Aussage der Autoren, **kein Zahlenwert** |
| An diesem Flügel streift der Hammer die linke Saite noch leicht | ebenda, S. 7534 | Beschreibung; Sonderfall dieses Modells |
| Der Grundton ist ähnlich stark, höhere Teiltöne sind ohne Pedal meist stärker; nach dem Anschlag kehrt sich der Unterschied um | ebenda, S. 7534 | gemessen |
| An Einzelsaiten (Tasten 1–9) kein großer Unterschied; kleine schreiben die Autoren dem weicheren Filz zu | ebenda, S. 7538 | gemessen, die Ursache ist vermutet |
| Mit zwei getroffenen Saiten ist die Kraft am Steg größer als mit einer; mit Una corda klingen die Teiltöne gleichmäßiger ab | *Modelling the una-corda effect in pianos*, Univ. Southampton 2024 (§4) | Simulation, C2 mit zwei Saiten |
| Una corda steuert den Nachklang | Weinreich 1977 (`2026-10-26_S155_bereich_latedecay.md`) | in S155 gelesen |

**Folge für UF11 a:** Kein Zahlenwert, also bleibt der Filz gleich.

### Gebaut und gemessen

Vorgabe des Flügels ohne Boden, Stufe −4. Unterschied mit gegen ohne Una corda:

| Taste | Saiten | Kontakt ms ohne / mit | Kraft N ohne / mit | 0–0,3 s | 0,5–1 s | 2–3 s | 4–6 s | Schwerpunkt Hz ohne / mit |
|---|---|---|---|---|---|---|---|---|
| 24 | 1 | 4,77 / 4,77 | 52,4 / 52,4 | 0 | 0 | 0 | 0 | 372 / 372 |
| 33 | 2 | 3,06 / 3,48 | 46,7 / 27,7 | −1,8 dB | +1,0 dB | +1,3 dB | +0,9 dB | 341 / 299 |
| 45 | 2 | 3,50 / 4,68 | 26,4 / 18,8 | −2,6 dB | +1,3 dB | +0,7 dB | −1,3 dB | 240 / 211 |
| 55 | 3 | 2,08 / 2,54 | 38,2 / 31,7 | −1,6 dB | +1,4 dB | +1,1 dB | +4,0 dB | 388 / 350 |
| 60 | 3 | 1,67 / 2,09 | 40,7 / 33,4 | −1,9 dB | −1,2 dB | +4,6 dB | +3,6 dB | 476 / 415 |
| 72 | 3 | 1,26 / 1,91 | 50,8 / 42,7 | −1,8 dB | +4,7 dB | +6,7 dB | −3,6 dB | 618 / 566 |
| 84 | 3 | 1,01 / 1,12 | 62,9 / 54,2 | −4,1 dB | −1,0 dB | −2,1 dB | −2,5 dB | 1055 / 1263 |
| 96 | 3 | 0,64 / 0,73 | 80,8 / 75,7 | −0,9 dB | +6,9 dB | +6,6 dB | 0 dB | 2361 / 2197 |

Das passt in der Richtung zu den Quellen: leiser im Anschlag, meist dunkler, meist mehr Nachklang. Ausnahme ist Taste 84: Dort steigt der Schwerpunkt, und der Nachklang wird schwächer. Diese Taste ist nicht weiter untersucht.

## 3. Quellen

- Lehtonen, Askenfelt, Välimäki 2009: <https://doi.org/10.1121/1.3162438>
- Stulov, Välimäki, Lehtonen 2012: <https://hal.science/hal-00810856v1/document>
- Tan, Kohlrausch, Hornikx 2019, *Sympathetic vibration in a piano*, ICA 2019 Aachen, 001474: <https://pub.dega-akustik.de/ICA2019/data/articles/001474.pdf>
- Miranda Valiente, Squicciarini, Thompson, Norris, Hernandez 2024, J. Phys.: Conf. Ser. 2909, 012036, doi 10.1088/1742-6596/2909/1/012036: <https://generic.wordpress.soton.ac.uk/isvr-new/wp-content/uploads/sites/422/2024/12/una-corda-effect-in-pianos.pdf>
