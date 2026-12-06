# Gegenproben am Befund S245 und Zielgrößen für den Teilplan 34m

> **Sitzung:** S246 (2026-12-06), Fable 5.2 (M1 a).  
> **Zweck:** die sieben Fragen des Befunds [2026-12-06_S245_befund_ic_vorlage.md](2026-12-06_S245_befund_ic_vorlage.md) an der
> Vorlage und an der genauen Eingangsimpedanz nachrechnen, bevor der Teilplan 34m entschieden wird.  
> **Programme:** [proben/2026-12-06_S246_passiv_naturtoene.cpp](proben/2026-12-06_S246_passiv_naturtoene.cpp) (Zeitschritt der
> Vorlage) und [proben/2026-12-06_S246_schwelle_linear.cpp](proben/2026-12-06_S246_schwelle_linear.cpp) (lineare
> Stabilitätsanalyse, kein Zeitschritt), gebaut mit [proben/2026-12-06_S245_bau.bat](proben/2026-12-06_S245_bau.bat).  
> **Rohausgaben:** [proben/2026-12-06_S246_passiv_naturtoene.txt](proben/2026-12-06_S246_passiv_naturtoene.txt),
> [proben/2026-12-06_S246_schwelle_linear.txt](proben/2026-12-06_S246_schwelle_linear.txt).  
> **Nichts im Repo geändert** außer diesem Ordner. Läufe mit Affinität auf CCD2.

## 1. Die Bohrung ist passiv, das Filter der Schleife nicht

Der Befund S245 las |R| bis 1,09 am Filter der Reflexion ab. Genau aus der Übertragungsmatrix gerechnet (Raster 0,25 Hz bis
5 kHz) bleibt die Reflexion am Ende des Zylinders bei allen drei Instrumenten unter 1:

| Instrument | genau: größtes \|R\| | Filter der Vorlage (höchstens 2048 Takte) | volles Filter |
|---|---|---|---|
| Posaune | 0,9983 | 1,021 bei 0 Hz (559 Takte) | gleich |
| Alphorn | 0,9994 | **1,094 bei 146,5 Hz** (2048 Takte) | 1,090 bei 46 Hz (8192 Takte) |
| Trompete | 0,9995 | 0,9988 | 0,9998 |

- `kettenmatrix` und `wellenzahl` tragen keinen Fehler. Der Fehler entsteht in `schleifenFilter` / `firAus`: Die Reflexion
  wird auf 16 384 Frequenzen abgetastet, zurücktransformiert, auf die erste Hälfte und 99,99 % der Energie gekürzt und
  ausgeblendet.
- Beim Alphorn enthält der „Rest“ das ganze Horn. Tiefe Frequenzen laufen darin viele Male hin und her, bevor sie in den
  Zentimeter Zylinder zurückkehren; die Antwort ist viel länger als das Filter.

Was die Schleife damit als Eingangsimpedanz darstellt (mit Kessel, an den Spitzen):

| Spitze des Alphorns | genau MΩ | Schleife mit 2048 Takten | Schleife mit 8192 Takten |
|---|---|---|---|
| 1 (50,0 Hz) | 14,7 | 2,8 bei −107 Cent | 7,0 bei −14 Cent |
| 2 (102,4 Hz) | 25,4 | 6,8 bei −65 Cent | 17,6 bei −8 Cent |
| 3 (163,8 Hz) | 34,2 | 12,8 bei −56 Cent | 30,0 bei −5 Cent |
| 4 (216,9 Hz) | 40,2 | 18,7 bei −35 Cent | 40,2 bei −2 Cent |
| 5 (265,9 Hz) | 49,9 | 28,8 bei −24 Cent | 50,6 |
| 6 (315,4 Hz) | 67,7 | 50,6 bei −14 Cent | 67,1 |
| 8 (418,0 Hz) | 73,3 | 72,3 bei −5 Cent | 72,8 |

Posaune (708 Takte) und Trompete (523 Takte) treffen die Lage auf −7 … +5 Cent (Posaune Spitze 1: −18 Cent); die Posaune
verliert an den Spitzen 2–9 rund 10–20 % der Höhe.

**Folgerung:** Der Aufbau „Zylinder als Verzögerung, Rest als Filter“ trägt Posaune und Trompete, nicht ein Horn ohne
Zylinder. Ein viermal längeres Filter kostet rund viermal die Rechenzeit (das Alphorn läge bei rund 14 % der Echtzeit statt
3,5 %) und trifft die Spitzen 1–3 immer noch nicht.

## 2. Das Alphorn der Vorlage spricht auch an seinen eigenen Naturtönen nicht an

Raster am Zeitschritt der Vorlage: je Spitze n der Eingangsimpedanz acht Lippen (f_L / Spitze 0,70 … 1,05) mal zwölf feste
Drücke (150 … 14 000 Pa), 0,8 s.

- Spitzen 2–6: kein Ton in keiner Zelle; an Spitze 2 werden 37 von 96 Zellen NaN (ab 1300 Pa).
- Spitzen 7–9: Töne nur ab 4500 Pa und 200–800 Cent über der Spitze, also an höheren Spitzen.
- Spitzen 10–12: Töne an der Spitze ab 3000–4500 Pa.
- Mit einer Lippe, deren Masse mit 1 / f_L wächst (µ = 1,3 · 233 Hz / f_L), verschwinden die NaN; die Spitzen 2–9 sprechen
  weiter nicht an.
- Posaune und Trompete sprechen im selben Raster ab Spitze 2 an (Posaune 150 Pa an Spitze 2 bis 10 000 Pa an Spitze 9).

Die stummen Tasten des Befunds S245 sind also nicht nur Tasten zwischen den Naturtönen. Das Alphorn der Vorlage spielt seine
tiefe und mittlere Lage gar nicht.

## 3. Die Anblasschwelle aus der linearen Stabilitätsanalyse

Die Vorlage rechnet dasselbe Modell wie Mattéoli u. a. 2021 (arXiv 2112.08751, Gl. 1–3, am Seitenbild S. 2 gelesen): Lippe
mit einem Freiheitsgrad, nach außen schlagend, Fluss nach Bernoulli, Bohrung über ihre Eingangsimpedanz. Um das
Gleichgewicht linearisiert gilt an der Schwelle 1 / Z + A · G + B = 0 (Herleitung im Kopf des Programms). Das Programm sucht
je Lippenfrequenz die kleinste Schwelle und je Spitze deren Tal über f_L. Es braucht keinen Zeitschritt und kein Filter und
ist damit ein Bezug, der mit der Schleife keine Quelle teilt außer der Übertragungsmatrix.

**Lippen:**

| Kürzel | µ kg/m² | Q | Breite | Ruhespalt | Herkunft |
|---|---|---|---|---|---|
| V | 1,3 | 5 | 10 mm | 0,29 mm fest | Vorlage („nur Bericht“, von Petiot und Willemsen übertragen) |
| M | 9,1 (1 / µ = 0,11 m²/kg) | 7 | 12 mm | 0,074 m·Hz / f_L | Mattéoli u. a. 2021 Tab. 1 S. 6 (am Seitenbild gelesen), „mostly taken from Velut et al., 2017“; der Ruhespalt ∝ 1 / f_L ist dort an Messungen von Elliott & Bowsher 1982 angepasst (Abb. 3) |

**Posaune, 1. Lage (Bohrung der Vorlage):**

| Spitze | Hz | \|Z\| MΩ | Schwelle V | Schwelle M | Ton über der Spitze (M) |
|---|---|---|---|---|---|
| 2 | 113,3 | 27,2 | 72 Pa | 725 Pa | +194 Cent |
| 3 | 179,0 | 18,5 | 177 Pa | 1346 Pa | +74 Cent |
| 4 | 238,4 | 15,9 | 334 Pa | 2291 Pa | +45 Cent |
| 5 | 304,9 | 14,2 | 615 Pa | 4218 Pa | +31 Cent |
| 6 | 373,4 | 11,3 | 1176 Pa | 9354 Pa | +23 Cent |
| 7 | 434,1 | 8,4 | 2253 Pa | 22 250 Pa | +18 Cent |
| 9 | 562,2 | 7,0 | 6001 Pa | 72 173 Pa | +16 Cent |
| 10 | 628,9 | 5,1 | 13 262 Pa | 182 192 Pa | +14 Cent |

- Die Schwellen mit Lippe V decken sich mit dem Raster am Zeitschritt (dort 150 / 250 / 600 / 1300 / 2000 / 4500 / 7000 /
  10 000 Pa an den Spitzen 2–9, auf dem groben Raster). An der Posaune rechnet der Zeitschritt also, was das Modell sagt.
- Gemessene kleinste Schwellen an der Posaune (Gilbert u. a. 2018, als rote Punkte in Mattéoli Abb. 4; **grob abgelesen,
  nicht vermessen**): rund 1 kPa bei 115 Hz bis rund 6 kPa bei 450 Hz. Lippe V liegt unten um mehr als den Faktor 10
  darunter, Lippe M trifft die Spitzen 2–4 und läuft darüber davon.
- Dass Lippe M darüber davonläuft, liegt an der Bohrung: Die Spitzen der Vorlage fallen von 27 auf 5 MΩ. Der Vorlage fehlt
  das Mundstück als Engstelle (`ic/offen.md`: „Mundstück: Hals und Seele — nicht gebaut, nur der Kessel“).

**Trompete, offen — Mundstück als ein Volumen (Vorlage) gegen Mundstück als Abschnitte (Soares u. a. 2025 Abb. 4, dieselben
acht Punkte, die die Vorlage zitiert):**

| Spitze | Vorlage: \|Z\| MΩ | Schwelle V | mit Mundstück: \|Z\| MΩ | Schwelle V | Schwelle M |
|---|---|---|---|---|---|
| 2 (rund 235 Hz) | 52,7 | 300 Pa | 64,9 | 364 Pa | 1790 Pa |
| 3 | 29,2 | 639 Pa | 49,6 | 936 Pa | 3729 Pa |
| 4 | 30,8 | 1153 Pa | 74,2 | 1378 Pa | 4295 Pa |
| 5 | 22,4 | 2521 Pa | 95,8 | 2137 Pa | 5337 Pa |
| 6 | 14,0 | 5824 Pa | 87,9 | 2839 Pa | 6647 Pa |
| 7 | 12,1 | 10 294 Pa | 64,7 | 3243 Pa | 8500 Pa |
| 8 | 9,5 | 22 997 Pa | 42,9 | 4111 Pa | 14 867 Pa |

- Mit dem Mundstück als Abschnitten steigen die Spitzen 4–8 auf das Drei- bis Sechsfache; die Schwelle über die Spitzen 2–8
  spannt den Faktor 11 statt 77 (Lippe V).
- Das ist die Hauptursache der 29 LU (Trompete) und 45 LU (Posaune) über den Umfang und der stummen oberen Ränder: Der Druck
  folgt in der Vorlage der Schwelle, und die Schwelle läuft oben davon, weil die Mundstückresonanz fehlt. Unten ist sie mit
  Lippe V zehnmal zu klein.

**Alphorn der Vorlage, Lippe V:** Die Analyse findet an jeder Spitze eine Schwelle (98 Pa an Spitze 2, 1077–2815 Pa an den
Spitzen 6–12). Der Zeitschritt findet an den Spitzen 2–9 keine. Für die Spitzen 1–5 erklärt das Abschnitt 1 (die Schleife
stellt 20–60 % der Höhe dar). Für die Spitzen 6–9 ist der Unterschied **nicht geklärt**.

## 4. Die Lippe öffnet auf Zentimeter, weil sie siebenmal zu leicht ist und der Druck zu hoch

Statische Öffnung y = Δp / (µ ω_L²) an F♯2 (f_L 96,5 Hz):

| Druck | Lippe V (µ 1,3) | Lippe M (µ 9,1) |
|---|---|---|
| 18 200 Pa (Vorlage, weil die Schwelle fehlt) | 38 mm | 5,4 mm |
| 1000 Pa (Größenordnung der gemessenen Schwelle) | 2,1 mm | 0,30 mm |

Die Kette des NaN aus S245 ist damit: Filter zu kurz → keine Schwelle gefunden → 18 200 Pa bei jeder Stärke → Lippe weit
offen → der Fluss wird aus dem Kesseldruck des vorigen Takts gerechnet, und diese Rückkopplung wird bei großem Spalt und
großer Wellenimpedanz (Alphorn 17,4 MΩ, Posaune 2,7 MΩ) instabil. Der letzte Schritt ist eine Abschätzung, nicht gemessen.

## 5. Die Längenlücke des Alphorns löst sich auf

Bohrung nach den Quellen: Marcinnò u. a. 2026 Tab. 3 Horn 3 mit R1 = 6,5 mm und R5 = 51,5 mm (S. 7), Kegel 4 als Kegel,
Becher nach der Ablesung der Werkbank von Abb. 3b (Mittellinie 590 mm; **nicht gegengelesen**, die Form der Aufweitung ist
angenommen), Mundstück nach Schneider 1995 S. 15–16 (Kessel 18,0 mm weit und 23 mm tief, Engnis 4,8 mm auf 15 mm, danach
konisch auf 10 mm; 100 mm lang). Luft 20 °C.

| Fassung | Länge ohne Mundstück | Spitzen 3–12 gegen n · 46,25 Hz | Spitze 2 | gespielter Ton 3–12 gegen die Reihe (Lippe M) |
|---|---|---|---|---|
| Vorlage | 3,095 m | +288 … +198 Cent | +177 Cent | +317 … +225 Cent |
| nach den Quellen, wie in Tab. 3 | 3,175 m | +109 … +101 Cent (höchstens +144) | +34 Cent | +144 … +138 Cent |
| (a) ein Stück von 27,2 cm in der Fuge 0,9 m hinter dem Anfang | **3,446 m** | −19 … +16 Cent | −164 Cent | +12 … +39 Cent, Spitze 9 ohne Schwelle |
| (c) alle Längen mal 1,0859 | **3,447 m** | −32 … +7 Cent | −107 Cent | +4 … +29 Cent |

- Auf Fis gestimmt (Median der Spitzen 3–12 auf null) wird die Bohrung der Quellen **3,45 m** lang. Die Hersteller nennen
  3,40–3,47 m, resunar ausdrücklich 3,44 m ohne Mundstück (Bericht S203). Das Modell und die Hersteller stimmen überein;
  dem Horn 3 der Tab. 3 fehlen gegenüber einem Fis-Horn rund 27 cm.
- Prüfstein Schneider S. 17 (19 cm in der Fuge senken um einen Halbton): an Fassung (a) −85 Cent.
- Der gespielte Ton liegt nach der Analyse 20–37 Cent über der Spitze. Gestimmt wird deshalb am gespielten Ton, nicht an der
  Spitze; die Länge wächst dabei um rund 1,5 %. Wärmere Luft im Horn wirkt entgegen (1 % je 6 °C).
- Die Spitze 2 liegt in beiden Fassungen einen Halbton oder mehr zu tief. Sie hängt am Becher, dessen Form angenommen ist.

## 6. Was offen bleibt

- Warum der Zeitschritt am Alphorn der Vorlage an den Spitzen 6–9 nicht anspricht, obwohl die Schleife dort die Impedanz
  trifft und die Analyse Schwellen von 1077–2320 Pa gibt.
- Maße eines Posaunenmundstücks mit Quelle (Kessel 11,6 cm³ steht „nur Bericht“, Engnis und Rückbohrung fehlen).
- Lippenwerte für Trompete und Alphorn mit Quelle (Lippe M ist an Posaunisten gemessen).
- Gemessene Blasdrücke je Ton und Stärke als Bezug für den Weg der Expression.
- Die Ablesung des Bechers von Abb. 3b am Seitenbild.
- Die roten Punkte in Mattéoli Abb. 4 genau ablesen oder an Gilbert u. a. 2018 nachlesen.
