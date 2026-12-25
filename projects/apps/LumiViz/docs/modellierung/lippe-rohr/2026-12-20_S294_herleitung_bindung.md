# Herleitung 34m-10h: Bindung am Blech — Legato, Lippenbindung, Glissando (Klasse 7)

> **Sitzung:** LumiViz_Session294 (2026-12-20), Fable 5.2 (Freigabe Patrik FB1 a für genau diesen Fall), gestartet von S285; ein
> Recherche-Agent  
> **Auftrag:** Teilschritt 34m-10h (Konzept §6, BG1 a): der Übergang im laufenden Ton ohne neuen Ansatz und ohne Abriss — Zielton,
> Lippe und an der Posaune die Länge des Zugs wechseln; Zeit und Verlauf gegen Quellen; Teilplan für den Bau. Nur die
> Herleitung, kein Bau  
> **Befund davor:** [2026-12-20_S293_rechenfassung4.md](2026-12-20_S293_rechenfassung4.md) (Lippe mit zwei Schwingungen,
> Rechenfassung 4), [proben/2026-12-17_S281_lippe_und_kanaele.md](proben/2026-12-17_S281_lippe_und_kanaele.md) (mit der alten
> Lippe am Wechsel des Naturtons 0,25–0,75 s ohne Ton)  
> **Proben:** [proben/2026-12-20_S294_bindung_messung.md](proben/2026-12-20_S294_bindung_messung.md) (Protokoll aller Runden),
> `proben/2026-12-20_S294_bindung_laeufe_<runde>.md` (je Lauf), Rechnung `proben/2026-12-20_S294_bindung_probe.cpp`  
> **Recherche:** [recherche/2026-12-20_S294_bindung_zug_zunge_ventil_agent.md](recherche/2026-12-20_S294_bindung_zug_zunge_ventil_agent.md)
> (Agent; die hier verwendeten Zahlen am Text bzw. am Seitenbild gegengelesen, §3)  
> **Stand:** entschieden (BH1 a, BH2 a, BH3 a; §11, §12); 34m-10h-1 bis -3 gebaut (S295, [proben/2026-12-20_S295_bindung_kern.md](proben/2026-12-20_S295_bindung_kern.md)), offen 34m-10h-4 bis -6 (§9)

## 1. Ergebnis in Kürze

1. **Der Übergang gelingt schon.** Der Kern rechnet seit Rechenfassung 1 eine Kette verbundener Noten als einen Ton (IC T2 a);
   nur gibt ihm die App am Blech nie eine. Mit der Lippe mit zwei Schwingungen wechselt die Kette an 87 Paaren mal drei
   Stärken (261 Läufe, alle drei Instrumente) **ohne falschen Ton und ohne Abriss** auf die zweite Note. Die Lippe springt
   dabei; die Zeit des Übergangs ist ein Ergebnis der Rechnung, kein Wert.
2. **Was dem Kern fehlt, ist der Blasdruck der zweiten Note.** Er bläst die ganze Kette mit dem Druck der ersten: aufwärts im
   pp liegt der unter der Schwelle der zweiten, der Ton stirbt (Posaune B♭3 → F4 −20 dB, Alphorn 4. → 8. Naturton −75 dB).
3. **Gegen die Messung** (Logie 2012, Horn, zwei Spieler): Quarte vom 3. auf den 4. Teilton 70–80 ms, am Alphorn gerechnet
   48–74 ms; Oktave vom 4. auf den 8. 70–100 ms, gerechnet 56–80 ms. Abwärts geht das Modell schneller als die Spieler
   (12–56 ms gegen rund 80 ms über Zwischenstufen).
4. **Langsame Lippen reißen ab.** Gleitet die Lippe in 80 ms, fällt an der Posaune in 21 von 48 Läufen der Lippenbindung der
   Ton aus. Die Lippe muss springen — so, wie Logie es am schnellen Spieler misst („within one cycle“).
5. **Ventile brauchen eine Zeit.** Springt die Länge, knackt es (größter Schritt von Takt zu Takt +27 dB über dem Dauerton);
   mit 20 ms Gleiten ist der Knack weg.
6. **Der Zug des Kerns ist rund fünfmal zu schnell** (die ganze Länge in 50 ms; gemessen 2–2,4 m/s Spitze, eine Bewegung
   0,2–0,4 s). Mit der Zeit der Hand und der Bewegung **mittig um den Wechsel** bleibt der Ton stehen (kein Abriss in 96
   Läufen); beginnt oder endet die Bewegung am Wechsel, reißt er in 10–16 von 96 ab.
7. **Glissando über den Zug** geht ohne jede Mulde (höchstens −1,4 dB), wenn Zug und Lippe gemeinsam gleiten.
   **Lippenglissando** an fester Bohrung geht an der Trompete und am Alphorn aufwärts; in der Tiefe (Posaune ohne Zug,
   Alphorn hinab auf die Naturtöne 2–5) reißt es ab.
8. **Weicher Stoß** als Mulde im Blasdruck (30–50 %, 60 ms) senkt den Pegel am Wechsel um 5–12 dB, ohne falschen Ton. Eine
   Messung dazu am Blech gibt es nicht; der Wert ist eine Annahme.

## 2. Ausgangslage im Kern

`simulate` (`Brass.cpp`) nimmt `BrassStroke::kette`: ab `ChainLink::fromS` gilt die Lippe der nächsten Note (`lipPerNote`,
gestimmt), der Zug läuft mit `slideMaxM / slideMotionS` auf ihre Länge, Ventile springen. `strokeFrom` (`BrassCore.cpp`) füllt
die Kette aus `ToneJob::notes` — `ChainNote::bindung` liest niemand, und die Planung der App bildet Ketten nur aus
Griffen eines Saitensatzes (`Saitenplan`), am Blech also nie. Jede Note ist heute ein eigener Ton mit Zungenstoß; zwei
Töne überlappen im Nachklang des ersten.

Aus der ersten Note der Kette stammen heute: der Blasdruck (`pressureMax`, `fixedThreshold`, `fixedEnd`), Stärke und Rest der
Anschlagstufe (`levelAt(spiel, erste.note, auftrag.stufe)`; die Kette hat eine einzige Stufe), der Schub (`levelWithFactor`).
Je Note stimmen schon: Lippe bei pp / mf / ff, Zusatzlänge, Growl.

Mit den **Linien allein** (*lip*, *pitch*) geht die Bindung nicht: *lip* stellt die Lippe gegen die gestimmte der *gespielten*
Taste — die gestimmte der Zieltaste kennt der Nutzer nicht (sie liegt je Taste 27–262 Cent unter dem Ton) —, der Blasdruck
bleibt, Zug und Ventile bleiben; *pitch* bewegt Zug und Lippe gemeinsam und bleibt auf dem Teilton.

## 3. Was gemessen ist

| Größe | Wert | Quelle, Stelle | gelesen |
|---|---|---|---|
| Lippenbindung, Zeit zwischen den stehenden Tonhöhen des abgestrahlten Schalls | Oktave (4. → 8. Teilton, D3 → D4) 70 / 90 / 100 / 100 ms; Quarte (3. → 4., C3 → F3) 70 / 70 / 70 / 80 ms; zwei Hörner, zwei Spieler | Logie 2012 (PhD Edinburgh) Tab. 3.1, S. 44; dieselben Messungen Logie u. a. 2009, Stevenson 2009 §5.7 | Text |
| Lippenfrequenz aufwärts | Sprung „within one cycle of the lips“ | Logie 2012 Abb. 4.4 oben, S. 80 | Seitenbild |
| Lippenfrequenz abwärts (8. → 4.) | von 290 auf 148 Hz in rund 80 ms, in Stufen an den Teiltönen 7, 6, 5 (je rund 10 ms, bis 165 Cent unter der Resonanz) | Logie 2012 Abb. 4.4 unten, §3.3.3 | Seitenbild, Text |
| Blasdruck über die Bindung aufwärts | sinkt zuerst um rund 20 % (Tiefpunkt rund 70 ms vor dem Sprung), steigt dann über rund 200 ms auf das 1,45-Fache; der Sprung liegt in der Mitte des Anstiegs | Logie 2012 Abb. 4.3 oben, S. 79 | Seitenbild |
| Blasdruck abwärts | fällt gleichmäßig über rund 270 ms auf das 0,62-Fache; der Tonwechsel liegt in der zweiten Hälfte | Abb. 4.3 unten | Seitenbild |
| Schall am Wechsel | Spieler A (über die Zwischentöne): kein Loch; Spieler B (Sprung): rund 30 ms fast still, „not audible“ | Logie 2012 §3.3.2, S. 38–42 | Text |
| Lippenglissando | geübte Spieler gleiten ohne Zug über mehrere Resonanzen | Boutin, Smith & Wolfe 2020, S. 4142 | Text |
| Zug der Posaune, Geschwindigkeit | 2 m/s „not unusual“; Beschleunigung über rund 0,1 s | Kemp u. a. 2015, Abstract und §2.2 | Text |
| Zug, ein schneller Zug über 300 mm | rund 0,3 s, Spitze 1,5–2 m/s, rund ±10 m/s² | Kemp u. a. 2015 Abb. 2 | Seitenbild |
| Zug im Spiel (60 Schläge je Minute) | Lage 2 ↔ 6 (0,43 m) Spitze 2,3–2,5 m/s; rund 0,2 m 1,5–2 m/s; Nachbarlage (0,08 m) rund 0,5 m/s | Ekdahl 2001 (KTH) Abb. 5.4, S. 30 | Seitenbild |
| Ventilbindung | „lasts about 20-30 milliseconds“; Pumpventil glissandoartig | IWK Wien, Seite „The Viennese Horn“ (nach Widholm) | Text der Seite; die Arbeit selbst nicht |
| Legato-Zunge am Blech | **keine Messung gefunden** (Druck oder Fluss über einen weich angestoßenen Wechsel) | Bericht des Agenten §2 | — |

Zwei Vorbehalte. Die Achse von Abb. 4.3 trägt 200–400 „Pa“, die Fassung in Logie u. a. 2010 „mBar“ 2–3,5 — beides zu klein für
einen Blasdruck; verwendet ist nur der **Verlauf** (Verhältnisse, Zeiten). Die Unterschrift von Abb. 4.4 nennt abwärts „8 ms“,
gezeichnet sind rund 80 ms (0,29 → 0,37 s); gelesen ist die Kurve. Die Lippenbindung ist nur am Horn gemessen, an Trompete,
Posaune und Alphorn nicht; das Alphorn (3,40 m) liegt dem Horn in D (4,42 m) am nächsten.

## 4. Die Probe

`2026-12-20_S294_bindung_probe.cpp` stellt den Zeitschritt des Kerns für eine Kette aus zwei Noten nach (ohne Growl, Dämpfer,
Zufall) und lässt Lippe, Blasdruck, Zug und Ventile je für sich über die Zeit führen. Die Fassung `core_models` ist Abtastwert für
Abtastwert gleich `computeBrassToneControlled` (größte Abweichung 0 in 261 Läufen). Gestimmte Instrumente aus
`werte/blech_ic.txt`; Wechsel nach 1,5 s (Alphorn 2,5 s); Stärken e = 0,2 / 0,5 / 0,9.

Paare: Posaune 32 (Lippe bei fast gleichem Zug, Zug auf demselben Teilton, beides; mit Pedalton), Trompete 24 (Lippe bei
gleichem Griff, Ventil auf demselben Teilton, beides), Alphorn 31 (Nachbarn, Sprünge, der 2. Naturton; darin die Paare des
Prüfsteins `Alphorn_PN_edit_lip_F4`: 66 → 61, 61 → 70, 70 → 66, 61 → 68).

Maße (alle am abgestrahlten Schall bzw. am Kesseldruck): **Mulde** = tiefster Pegel nach dem Wechsel gegen den leiseren der
beiden Dauertöne; **Abriss** = länger als 20 ms mehr als 20 dB darunter; **an** = ab dem Wechsel, bis die zweite Tonhöhe
bleibend auf ±25 Cent steht; **Sprung** = größter Schritt von Takt zu Takt um den Wechsel gegen den der Dauertöne (Knack);
**Ziel** = Tonhöhe am Ende gegen den Zielton. An der Oktave liest der Tonhöhenmesser die Ankunft unsicher (er kippt zwischen
Grundton und Oktave); dort gilt das Bild.

## 5. Lippe und Blasdruck (Runden 1, 2, 5)

Fassungen: `core_models` wie heute; `p0` Blasdruck in 200 ms auf den der zweiten Note, Mitte am Wechsel, Lippe springt; `p30` / `p80`
dazu die Lippe gleitend in 30 / 80 ms.

| Instrument, Art | Richtung | `core_models` Mulde Median / tiefste | `p0` | `p30` | `p80` | Abriss `p0` / `p30` / `p80` | `p0` an Median / größte |
|---|---|---|---|---|---|---|---|
| Posaune, Lippe | auf | −7,1 / −10,9 dB | −5,9 / −8,8 | −8,9 / −13,6 | −18,7 / −34,7 | 0 / 0 / 6 von 24 | 35 / 56 ms |
| Posaune, Lippe | ab | −9,4 / −15,3 | −8,8 / −13,2 | −15,8 / −25,1 | −27,9 / −44,5 | 0 / 1 / 15 von 24 | 40 / 76 |
| Trompete, Lippe | auf | −0,6 / −6,9 | −0,3 / −4,6 | −0,6 / −9,4 | −4,2 / −17,9 | 0 / 0 / 0 von 18 | 10 / 33 |
| Trompete, Lippe | ab | −0,9 / −2,6 | −0,9 / −3,3 | −2,0 / −15,4 | −3,0 / −38,0 | 0 / 0 / 1 von 18 | 10 / 23 |
| Alphorn, Nachbarn | auf | −3,3 / −9,6 | −2,5 / −6,2 | −4,7 / −7,9 | −5,1 / −12,5 | 0 / 0 / 0 von 33 | 22 / 74 |
| Alphorn, Nachbarn | ab | −1,0 / −3,3 | −1,2 / −4,7 | −1,7 / −7,9 | −3,7 / −14,5 | 0 / 0 / 0 von 33 | 14 / 56 |
| Alphorn, Sprünge | auf | −2,0 / −7,1 | −0,9 / −4,7 | −0,6 / −3,5 | −2,6 / −9,3 | 0 / 0 / 0 von 12 | 32 / 80 |
| Alphorn, Sprünge | ab | −1,6 / −3,1 | −1,1 / −3,5 | −2,1 / −6,7 | −3,0 / −15,1 | 0 / 0 / 0 von 9 | 12 / 16 |

Falscher Ton: in keiner Fassung, an keinem Paar (mit `p0` Ziel innerhalb ±7 Cent).

**Lesart.** Die Lippe mit zwei Schwingungen trägt den Ton durch den Wechsel, solange sie *springt*: die Rohrwelle der ersten
Note hält die Lippe in Bewegung, bis die der zweiten zurückkommt. Gleitet sie langsam, steht sie zwischen zwei Resonanzen und
findet keine Last — in der Tiefe, wo die Resonanzen eine Quarte bis Quinte auseinanderliegen (Posaune Teiltöne 2–4),
reißt der Ton; in der Höhe (Alphorn ab dem 6., Trompete) kaum. Das ist dieselbe Lücke, die S286 am Wechsel des Naturtons über
die Linie *lip* fand, nur wird sie beim Sprung nicht durchlaufen.

**Der Blasdruck.** `core_models` hält den Druck der ersten Note. Aufwärts im pp fällt er unter die Schwelle der zweiten: Posaune
58 → 65 (e 0,2) Pegel der zweiten Note −20,5 dB, Alphorn 54 → 66 −75 dB, 61 → 70 −76 dB (der Ton stirbt). Mit `p0` stehen alle.
Ob der Druck springt oder in 30 oder 200 ms geht, ändert Mulde und Ankunft um weniger als 1 dB und 5 ms (Runde 1, `d0` / `d30`);
die 200 ms sind die der Messung. Die Mulde von 20 % vor dem Aufwärtssprung (`pdip`, Logie Abb. 4.3 oben) ändert nichts Messbares.

**Gegen Logie.**

| Bindung | gemessen (Horn) | Modell (Alphorn, `p0`, e 0,2 / 0,5 / 0,9) |
|---|---|---|
| Quarte 3. → 4. Teilton aufwärts (49 → 54) | 70 / 70 / 70 / 80 ms | an 48 / 64 / 74 ms; Mulde −4,7 / −1,4 / −0,6 dB |
| Oktave 4. → 8. aufwärts (54 → 66) | 70 / 90 / 100 / 100 ms | an 56 / 74 / 80 ms; Mulde 0 dB |
| Oktave 8. → 4. abwärts (66 → 54) | rund 80 ms in Stufen | Sprung; steht nach 0–21 ms; Mulde −3,5 / −1,1 / −1,7 dB |
| Schall am Wechsel | A kein Loch, B rund 30 ms fast still | Mulde Median −0,3 … −9 dB, nie unter −22 dB |

Aufwärts trifft das Modell die Zeit ohne einen gestellten Wert. Abwärts ist es schneller und zeigt die Stufen nicht. Die
Nachbildung der gemessenen Lippenkurve abwärts (Runde 5, `Eb20`: 20 ms je Teilton, den die Lippe hinabgeht — die Oktave in 80 ms;
`Eb10`: die Hälfte) gibt die Dauer, aber nicht die Stufen, und kostet in der Tiefe:

| abwärts | `E` (Sprung) | `Eb10` | `Eb20` |
|---|---|---|---|
| Posaune, Lippe (24): Mulde Median / tiefste, Abriss | −8,6 / −13,7 dB, 0 | −10,9 / −18,8, 0 | −13,6 / −43,0, **4** |
| Posaune 58 → 46 (4. → 2.), mf | −5,5 dB | −17,2 | −24,1 |
| Trompete, Lippe (18) | −0,9 / −3,3, 0 | −1,6 / −8,9, 0 | −2,1 / −22,2, 0 |
| Alphorn, Sprünge (9) | −1,1 / −3,5, 0 | −1,7 / −8,4, 0 | −2,3 / −15,1, 0 |
| Alphorn 66 → 54, mf: an | 0 ms (Messer unsicher) | 48 ms | 90 ms |

**Der 2. Naturton des Alphorns** (92,5 Hz) schwingt langsam ein: 49 → 42 braucht 0,9–1,2 s und liegt so lange 12–19 dB unter dem
Dauerton, 42 → 49 0,16–0,19 s. Das ist sein Einschwingen, nicht die Bindung (jede Fassung zeigt es).

**Spitzen.** An der Trompete im ff schießt der Schalldruck in den 15 ms nach dem Wechsel bis 8,9 dB über die Spitze des
Dauertons (65 → 70, 63 → 65): steile Fronten, solange die Lippe umlernt. Mit weichem Stoß 30 % sind es 4,7 dB. Eine Messung dazu
fehlt; als Eigenschaft festgehalten.

## 6. Ventile (Runde 3)

Heute springt die Zusatzlänge. Am Ausgang steht dann nach einer Laufzeit ein einzelner Abtastwert mit dem Dreifachen der Spitze
(63 → 65, ff: −4,7 Pa gegen 1,7–2,5 Pa; größter Schritt je Takt 3,2 Pa). Gleitet die Länge (halber Kosinus ab dem Wechsel):

| Ventilpaare (15 je Richtung) | Sprung | 10 ms | 20 ms | 30 ms | 50 ms |
|---|---|---|---|---|---|
| größter Schritt gegen den Dauerton, auf / ab | +26,9 / +10,3 dB | +14,5 / +9,2 | +19,2 / +10,4 | +19,2 / +12,1 | +18,8 / +11,5 |
| Mulde tiefste | −3,7 dB | −3,5 | −5,3 | −6,2 | −9,5 |
| an größte | 12 ms | 18 | 23 | 28 | 68 |

Der Knack ist ab 10 ms weg (was bleibt, sind die steilen Fronten aus §5, wie an den Lippenpaaren ohne Ventil: +11,9 dB). 20 ms
ist die untere Zahl der einzigen Quelle; das Gleiten der Länge steht für das halb gedrückte Pumpventil (dort „glissandoartig“).
Belegkraft: Annahme mit schwacher Quelle.

## 7. Der Zug der Posaune (Runden 3 bis 5)

**Zeit.** `slideMotionS` = 0,05 s für die ganze Zusatzlänge (1,06 m) heißt: die Hand legt 0,53 m in 50 ms zurück, 10,6 m/s.
Gemessen sind 2–2,5 m/s Spitze. Aus Ekdahl Abb. 5.4 (Lage 2 ↔ 6: 0,43 m, Spitze 2,3–2,5 m/s) und Kemp Abb. 2 (0,3 m in 0,3 s, ±10 m/s²)
folgt für eine schnelle Bewegung — erst beschleunigen, dann bremsen —

T = 2 · √(Weg der Hand / a), a = 13 m/s²; Spitze √(a · Weg): 0,43 m → 2,36 m/s, T 0,36 s; 0,30 m → 1,97 m/s, 0,30 s; 0,08 m → 0,16 s.

Im ruhigen Spiel sind Nachbarlagen langsamer (Ekdahl: 0,5 m/s, rund 0,25 s); das Gesetz ist die schnelle Grenze. Weg der Hand =
halbe Änderung der Zusatzlänge.

**Lage der Bewegung zum Wechsel** (Lippe springt am Wechsel, Blasdruck wie `p0`; 32 Paare, 96 Läufe):

| Fassung | Abriss | Mulde Median auf / ab | tiefste | an Median / größte |
|---|---|---|---|---|
| Zug wie heute (`p0`) | 0 | −6,3 / −7,8 dB | −16,1 | 35 / 116 ms |
| Bewegung beginnt am Wechsel (`g0`) | **16** | −7,0 / −9,0 | −51,0 | 72 / 688 |
| **Mitte der Bewegung am Wechsel (`g50` = `E`)** | **0** | −6,8 / −8,9 | −21,6 | 39 / 134 |
| Bewegung endet am Wechsel (`g100`) | **10** | −6,6 / −9,5 | −44,8 | 36 / 278 |

Endet die Bewegung am Wechsel, springt der Ton schon vorher auf den Nachbarteilton (bei langem Zug passt die alte Lippe auf den
nächsthöheren: 58 → 54 klingt 150 ms lang wieder bei 233–239 Hz, 20 dB leiser); beginnt sie erst dort, steht die neue Lippe
zu lange an der alten Länge. Mittig trägt die Lippe je die halbe Strecke. Dabei schmiert die Tonhöhe: 58 → 54 (Hand 0,39 m,
T 0,35 s) sinkt vor dem Wechsel 150 ms lang um rund 80 Cent und läuft danach 100 ms von 195 auf 185 Hz. Das ist das Schmieren,
das Posaunisten mit der Legato-Zunge decken.

**Weicher Stoß** (Mulde im Blasdruck, 60 ms breit, Mitte am Wechsel; mit `g50`):

| Tiefe | Mulde Median auf / ab | tiefste | Abriss von 96 |
|---|---|---|---|
| 0 | −6,8 / −8,9 dB | −21,6 | 0 |
| 30 % | −9,6 / −12,0 | −25,5 | 0 |
| 50 % | −12,4 / −15,2 | −29,1 | 4 |
| 80 % | −16,5 / −20,1 | −30,5 | 19 |
| 100 % | −19,1 / −22,4 | −32,7 | 40 |

An Trompete und Alphorn (Runde 4, Ventile 20 ms): 30 % → Mulde Median −5,4 / −3,1 dB und −5,9 / −4,6 dB; 50 % → −12,4 / −10,6 und
−10,3 / −9,3 dB; 100 % → −28 / −35 und −17 / −21 dB (das Alphorn klingt länger nach). Kein falscher Ton in 1.100 Läufen mit Stoß.
Der „Abriss“ ab 50 % ist hier gewollt — der Stoß *ist* die Mulde. Physik dahinter: die Zunge verengt den Weg zwischen Mundraum
und Lippen; das kleine Volumen vor der Zunge (einige cm³) folgt in unter 1 ms, der Druck an der Lippe ist die Mulde selbst.
Breite und Tiefe sind **Annahmen** (am Blech nichts gemessen; an der Klarinette berührt die Zunge im Portato das Blatt rund 37 ms —
Pàmies-Vilà u. a. 2018, nur als Angabe des Agenten, nicht am Text geprüft).

## 8. Glissando (Runde 3)

**Über den Zug** (Zug, Lippe und Blasdruck gleiten gemeinsam und kommen am Wechsel an; der Zug bleibt auf dem Teilton der ersten
Note, die Lippe behält ihr Verhältnis zum Ton; 12 Paare bis zur Quinte, 150 / 300 / 600 ms):

- Mulde höchstens −1,4 dB, kein Abriss, in allen 99 Läufen, die der Zug erreicht.
- Tonhöhe am Ende ±5 … ±18 Cent neben dem Zielton, weil die reine Längenrechnung (Länge mal f₁ / f₂) die gestimmte Lage nicht
  genau trifft (58 → 54: 0,804 m gegen gestimmt 0,861 m). Liegt die Zielnote gestimmt auf demselben Teilton, gleitet der Bau auf
  ihre **gestimmte** Lage und Lippe — dann stimmt das Ende.
- Liegt sie gestimmt auf einem anderen Teilton, aber auf dem der ersten in Reichweite (65 → 62: 6. Teilton, 0,650 m statt
  5. Teilton, 0,087 m), gleitet der Zug dorthin: +5 Cent, kein Abriss. Die Note klingt dann in der Ausweichlage weiter.
- Reicht der Zug nicht (62 → 65 verlangt kürzer als geschlossen), gibt es kein Glissando: der Kern bindet wie Legato.

**Lippenglissando an fester Bohrung** (Lippe und Blasdruck gleiten in 300 / 600 / 1000 ms, kommen am Wechsel an; über 3–4 Teiltöne):

| Instrument | Richtung | 300 ms: Mulde Median / tiefste, Abriss | 600 ms | 1000 ms |
|---|---|---|---|---|
| Trompete (58 ↔ 70, 65 ↔ 74) | auf | +1,3 / −3,0 dB, 0 von 6 | +0,4 / −0,5, 0 | −0,4 / −0,5, 0 |
| Trompete | ab | −12,0 / −18,4, 0 | −1,1 / −18,0, 0 | −0,6 / −0,7, 0 |
| Alphorn (8 Paare) | auf | −5,1 / −23,4, 2 von 12 | −2,7 / −9,5, 0 | −0,5 / −5,9, 0 |
| Alphorn | ab | −14,8 / −43,9, 3 | −24,0 / −42,2, 5 | −13,5 / −46,6, 4 |
| Posaune ohne Zug (46 ↔ 58, 53 ↔ 62) | auf | −42,6 / −54,5, 4 von 6 | −20,0 / −30,6, 3 | +2,0 / −10,9, 0 |
| Posaune ohne Zug | ab | −55,7 / −59,7, 6 | −26,7 / −40,8, 4 | −8,0 / −30,5, 2 |

Am Alphorn abwärts hängt es an der Tiefe: 66 → 54 und 70 → 61 gehen (−12 und −2 dB bei 600 ms), hinab auf die Naturtöne 2 und 3
reißt es (58 → 49 −28 dB, 54 → 42 1,2 s ohne Ton). Das Modell hat zwischen den tiefen Resonanzen keine Last für die Lippe;
Spieler können es (Boutin 2020). **Bekannte Abweichung**, Ursache dieselbe wie in §5.

## 9. Was daraus für den Bau folgt

Abgeleitet (ohne Entscheid, es gibt je nur einen sauberen Weg):

1. **Blasdruck je Note.** Schwelle, Ende der Kennlinie und Lippe je Stärke gelten je Glied; am Wechsel geht der Druck in 200 ms
   über (Mitte am Wechsel, log zwischen den Schwellen), die laufende Expression liegt darüber wie heute.
2. **Stufe je Note.** Gebundene Noten haben eigene Anschlagstärken; Stärke und Rest (`levelAt`, `levelWithFactor`) hängen an den
   Kurven *jeder* Taste. `ChainNote` bekommt eine Stufe in dB (ohne Angabe die des Auftrags — Bit für Bit wie heute);
   `InstrumentCore` 0.22.0. Der Kern `pluckedString` liest sie nicht (seine Kette schlägt nur einmal an).
3. **Ventile** gleiten 20 ms ab dem Wechsel (Tafelwert `valveTime`, Annahme nach der IWK-Angabe 20–30 ms). **Berichtigt S297 (BH4 a): 10 ms** —
   mit 20 ms brechen leise Ventilbindungen der Trompete ein; unter den 24 Paaren von §4 fehlten die betroffenen, und die 20–30 ms sind der
   hörbare Effekt, nicht der Weg des Ventils ([Protokoll S297](proben/2026-12-20_S297_boegen_messung.md) §3).
4. **Zug in der Kette:** Zeit der Hand T = 2 · √(Weg / a), a = 13 m/s² (Tafelwert `slideAcceleration`, abgelesen an Ekdahl Abb. 5.4 und
   Kemp Abb. 2), halber Kosinus, Mitte am Wechsel; frühestens ab dem vorigen Wechsel. Innerhalb einer Note (Linie *pitch*, Vibrato)
   bleibt `slideMotionS` — sonst klänge jeder bestehende Loop mit *pitch* an der Posaune anders; als Unstimmigkeit vermerkt
   (§10).
5. **Ketten in der App:** für einen Kern mit dauernder Anregung und Rechenweg Kette bildet die Planung Ketten aus den
   Artikulationen der Noten, ohne Saitensatz; eine Kette endet an einem Atemzeichen, an einer Pause und an einer Note ohne
   Bindung. Lunge, Atem-Linie, Streuung der Intonation (Versatz je Note auf *lip*) und Saat laufen über die Kette weiter.
6. **Ohne Bindung** ändert sich kein Bit (`blech_ic.txt`, Loop-Werte, Klangfassung): jede neue Rechnung nur in Ketten mit mehr
   als einem Glied.

Entschieden (§12): was Legato und Slide am Blech heißen und wo der weiche Stoß sitzt (BH1 a), die Lippe abwärts (BH2 a), Slide an
fester Bohrung (BH3 a).

### Teilplan (Vorschlag, für die Sitzung mit Opus; Nummern fest)

| Schritt | Inhalt | Schwelle |
|---|---|---|
| 34m-10h-1 | Kern: Blasdruck, Stufe, Schub je Glied; Druck über den Wechsel 200 ms; `ChainNote::stufe` (`InstrumentCore` 0.22.0, `checkJob`); Ventile 20 ms; Zug mit der Zeit der Hand; die Probe wird Messkette (`InstrumentMeasure/Bindung`: Mulde, Abriss, an, Sprung, Ziel) | Ton mit einem Glied Bit für Bit (`blech_ic.txt`); die 87 Paare mal 3 Stärken: kein falscher Ton (Ziel ±15 Cent gegen die Note allein), kein Abriss, Mulde ≥ −23 dB (Median ≥ −10 dB), an ≤ 150 ms (Trompete ≤ 40 ms; Alphorn vom / auf den 2. Naturton als bekannte Abweichung mit Wert), Sprung an Ventilpaaren ≤ +20 dB, Pegel der zweiten Note ±1 dB gegen die Note allein |
| 34m-10h-2 | Kern liest `ChainNote::bindung`: Legato, Slide (Zug: gestimmte Lage, Ausweichlage, sonst Legato; feste Bohrung nach BH3), weicher Stoß nach BH1; Tafelwerte mit Quelle und Belegkraft, Rechenfassung 5 nur, wenn ein Ton ohne Kette sich ändert (nicht erwartet) | Glissando über den Zug: Mulde ≥ −3 dB, Ziel ±20 Cent (gestimmte Lage ±5); weicher Stoß: Mulde im Band der Tafel in §7; Rechenzeit einer Kette je Sekunde wie ein einzelner Ton (Taktprobe) |
| 34m-10h-3 | App: Ketten für Kerne mit dauernder Anregung (Planung, Tonname, Tonspeicher, Freeze-Abdruck), Lunge und Atemzeichen über Ketten, Streuung je Note; neue Artikulation *Soft tongue* an der Note (BH1 a), `.lvloop` neue Fassung | Loop ohne Bindung: `Loop Values` und Klangfassung unverändert; ein Loop mit Kette gleicht dem Kern (Abtastwert für Abtastwert) |
| 34m-10h-4 (gebaut S296, XB2 a) | Instrument-Editor: Legato und Slide (und nach BH1 der weiche Stoß) an Blech-Noten nach Skizze (erst billigen lassen), Creator-Zeile mit den Werten des Instruments, Handbuch | je Bindungsart ein Fall durch den Editor, Bild |
| 34m-10h-5 (erledigt S297) | Bindebögen von Arban, Guilmant, Kühreihen aus der Partitur in die Schreiber; Prüfstein: eine Kopie von `Alphorn_PN_edit_lip_F4` mit Bindung (Patriks Datei bleibt); Loop-Werte, Spitzen, Balance, Kipper der Stücke; Hörliste gebunden gegen gestoßen | kein Ton der Stücke kippt (`LUMIVIZ_FLIPS_MEASUREMENT`), Spitze ≤ −1 dBFS, Balance im Band von GL1 a / KH3 a / AR4 a |
| 34m-10h-6 (erledigt S297) | Enger Satz unter beiden Compilern, Modul-Doku, Journal, Bericht | `*34m-*`, Leser der Loops und des Editors grün |

## 10. Bekannte Abweichungen und Offenes

- **Lippe abwärts** schneller als gemessen und ohne Zwischenstufen (§5; BH2).
- **Lippenglissando in der Tiefe** reißt ab (§8; BH3).
- **Alphorn, 2. Naturton:** Bindung auf ihn 0,9–1,2 s unter −12 dB.
- **Spitzen im ff** an der Trompete bis +8,9 dB über 15 ms (§5), ungemessen.
- **Zug innerhalb einer Note** weiter mit 10,6 m/s (§9 Punkt 4). Sauber wäre ein Zug mit begrenzter Beschleunigung überall;
  das ändert bestehende Töne mit *pitch* an der Posaune und gehörte in eine neue Rechenfassung.
- **Ausweichlage nach dem Glissando:** die Note bleibt bis zu ihrem Ende in der Lage des Glissandos (±18 Cent).
- **Große Sprünge der Stärke am Wechsel** (pp → ff) sind nicht gerechnet; die Probe hält die Stärke über die Kette.
- **Quellen:** Lippenbindung nur am Horn; Legato-Zunge ohne Messung; Ventilzeit aus einer Institutsseite. Widholm 1997 / 2016 und
  Fréour u. a. 2012 waren nicht zu lesen (Bericht des Agenten, Liste am Ende).
- Der Triller (Guilmant Takt 154) ist eine schnelle Kette aus Legato-Noten und fällt mit 34m-10h-1 ab; eigens zu prüfen. **Geprüft S297:** er
  fällt nicht ab — der Zug folgt dem Wechsel nicht, der Ton kehrt nie zum D4 zurück ([Protokoll S297](proben/2026-12-20_S297_boegen_messung.md) §4).

## 11. Vorlage (S294)

### BH1 — Was *Legato* am Blech heißt und wo der weiche Stoß sitzt

**Ort:** `ChainNote::bindung` (Neu / Legato / Slide, ZG3 b); Artikulationen *Legato* und *Slide* an der Note im Instrument-Editor;
Zeile 34m-10h im Konzept §6.

**Heutiger Wortlaut (Konzept, Zeile 34m-10h):** „Legato mit weichem Stoß, Lippenbindung (alle drei Instrumente, ‚lip glissando‘ nach
Boutin u. a. 2020) ohne Stoß, Glissando der Posaune über den Zug … Kern `lipReed` liest `ChainNote::bindung` (Neu / Legato /
Slide, ZG3 b)“.

**Problem:** Das sind drei Arten zu binden, die Schnittstelle kennt zwei. Ob gebunden mit oder ohne Zunge gespielt wird, ist in
den Noten eine Angabe an der Note (Bogen gegen Bogen mit Strichen); an der Posaune kommt dazu, dass ein Bogen dort immer mit
weicher Zunge gespielt wird, sobald der Zug läuft, weil sonst das Schmieren zu hören ist.

- **a (Empfehlung): beides — eine dritte Artikulation an der Note und der Stoß der Posaune von selbst.** „*Legato* bindet ohne
  Zunge: Lippe, Blasdruck, Ventile bzw. Zug wechseln im laufenden Ton. *Soft tongue* (neu, an der Note; `Slur::Soft`) bindet mit
  weichem Stoß: dazu sinkt der Blasdruck am Wechsel kurz ab (Werte des Instruments *Soft tongue depth* 50 %, *width* 60 ms). An der
  Posaune bekommt auch *Legato* einen leichten Stoß, wo der Zug läuft (*Slide legato tongue* 30 %; 0 = ohne). *Slide* ist das
  Glissando.“
- **b: nur Werte des Instruments.** „*Legato* bindet; wie weich angestoßen wird, ist ein Wert des Instruments (*Legato tongue*:
  Posaune 30 %, Trompete und Alphorn 0). An der Note gibt es nichts Neues.“
- **c: nur die Artikulation.** „*Legato* bindet immer ohne Zunge, auch an der Posaune; *Soft tongue* an der Note bindet mit Stoß.“

| | a | b | c |
|---|---|---|---|
| Lippenbindung und weich gestoßene Bindung im selben Stück, am selben Instrument | ja | nein | ja |
| Posaune, Bogen aus den Noten übertragen (Guilmant): Mulde Median auf / ab, tiefste | −9,6 / −12,0 dB, −25,5 (Stoß 30 %) | dasselbe | −6,8 / −8,9 dB, −21,6; Schmieren bis 250 ms offen zu hören |
| Trompete, *Soft tongue* 50 %: Mulde Median auf / ab | −12,4 / −10,6 dB | nur, wenn das ganze Instrument so gestellt ist | −12,4 / −10,6 dB |
| Alphorn, *Soft tongue* 50 % | −10,3 / −9,3 dB | wie Trompete | −10,3 / −9,3 dB |
| falscher Ton, Abriss ohne Stoß (Läufe) | 0 von 261 | 0 von 261 | 0 von 261 |
| Schnittstelle | `Slur::Soft`, eine Artikulation mehr, `.lvloop` neue Fassung, drei Tafelwerte | ein Tafelwert | `Slur::Soft`, Artikulation, `.lvloop` neue Fassung, zwei Tafelwerte |
| Belegkraft der Werte des Stoßes | Annahme (keine Messung am Blech) | Annahme | Annahme |

*Warum die Empfehlung:* Den Ausschlag gibt die fachliche Treue an zwei Stellen zugleich. Mit und ohne Zunge zu binden sind zwei
Spielweisen, die im selben Stück nebeneinander stehen (Arban bindet und stößt weich in einer Phrase) — das gehört an die Note,
nicht an das Instrument; b kann es nicht. Und die Posaune stößt im Legato von selbst weich an, weil ihr Zug 0,16–0,36 s braucht
und in dieser Zeit die Tonhöhe schmiert (gerechnet bis 80 Cent über 150 ms) — das gehört an das Instrument, sonst müsste jede
gebundene Posaunennote von Hand markiert werden; c lässt es weg. Für b spricht, dass es die Schnittstelle nicht anfasst; das
wiegt weniger, weil `Slur` und die Artikulationen ohnehin für dieses Blech gelesen werden und eine neue Dateifassung hier
nichts kostet, was später fehlte. Für c spricht die klare Regel „was an der Note steht, wird gespielt“; es wiegt weniger, weil
die übertragenen Bögen der Posaunenstimmen dann anders klingen, als ein Posaunist sie spielt. Die Empfehlung kippt zu b, wenn
die weich gestoßene Bindung im Editor nie einzeln gesetzt werden soll; zu c, wenn der Hörtest den Stoß der Posaune von selbst
als störend findet (dann genügt der Wert 0). Die Tiefen 30 % und 50 % sind in jedem Fall Annahmen und im Creator stellbar.

### BH2 — Wie die Lippe abwärts wechselt

**Ort:** Kern `lipReed`, Wechsel der Lippenfrequenz am Glied einer Kette.

**Heutiger Wortlaut (Code):** die Lippe springt am Wechsel der Note auf die gestimmte Lippe der nächsten, in beiden Richtungen.

**Problem:** Gemessen ist das nur aufwärts so (Logie 2012 Abb. 4.4 oben: „within one cycle“). Abwärts braucht die Lippenfrequenz am
Horn über eine Oktave rund 80 ms und geht in Stufen über die Teiltöne dazwischen (Abb. 4.4 unten); Spieler, die aufwärts
springen, können es abwärts nicht.

- **a (Empfehlung): die Lippe springt in beiden Richtungen.** „Am Wechsel gilt die gestimmte Lippe der neuen Note; wie lange der
  Übergang dauert, ergibt die Rechnung.“
- **b: abwärts gleitet sie 10 ms je Teilton, den sie hinabgeht.** „… abwärts gleitet die Lippe in 10 ms je Teilton auf die neue
  (die Oktave vom 8. auf den 4. in 40 ms).“
- **c: abwärts 20 ms je Teilton** (die gemessene Oktave in 80 ms).

| abwärts | a | b | c |
|---|---|---|---|
| Alphorn 66 → 54 (wie Logies Oktave), mf: steht nach | 0–21 ms | 48 ms | 90 ms (gemessen rund 80) |
| Stufen an den Teiltönen dazwischen | nein | nein | nein |
| Posaune, Lippenbindung (24 Läufe): Mulde Median / tiefste, Abriss | −8,6 / −13,7 dB, 0 | −10,9 / −18,8 dB, 0 | −13,6 / −43,0 dB, 4 |
| Posaune B♭3 → B♭2, mf: Mulde | −5,5 dB | −17,2 dB | −24,1 dB |
| Trompete, Lippenbindung (18): tiefste Mulde | −3,3 dB | −8,9 dB | −22,2 dB |
| Alphorn, Sprünge (9): tiefste Mulde | −3,5 dB | −8,4 dB | −15,1 dB |
| aufwärts | gleich in allen dreien (Quarte 48–74 ms gegen 70–80 gemessen, Oktave 56–80 gegen 70–100) | | |

*Warum die Empfehlung:* Den Ausschlag gibt, dass b und c von der Messung nur die Dauer nachstellen, nicht das, was sie zeigt:
die Stufen über die Zwischentöne erscheinen in keiner Fassung, dafür vertieft das Gleiten die Mulde, und c lässt an der Posaune
vier Töne abreißen. Das Modell hat in der Tiefe zwischen zwei Resonanzen keine Last für die Lippe (§5) — eine Lippe, die dort
verweilt, verliert den Ton; ein Spieler nicht. Solange diese Lücke besteht, ist der Sprung die treuere Rechnung, weil er das
Ergebnis (durchgehender Ton, richtige Note, aufwärts die gemessene Zeit) trifft. Für c spricht, dass es die einzige gemessene
Kurve der Lippe abwärts ist; es wiegt weniger, weil sie an einem Horn in hoher Lage (Teiltöne 8 → 4) gemessen ist und hier auf
Teiltöne 2–4 der Posaune übertragen würde, wo sie den Ton kostet. b ist der Mittelweg ohne Abriss, belegt aber weder die Dauer
noch die Stufen. Die Empfehlung kippt zu b, wenn der Hörtest die Bindung abwärts als zu hart findet (sie ist dann ein Tafelwert,
0 = Sprung); zu c erst, wenn die Lippe zwischen den Resonanzen trägt (dieselbe Arbeit, die das Lippenglissando in BH3 braucht).

### BH3 — Was *Slide* an fester Bohrung heißt (Trompete, Alphorn, Posaune über den Zug hinaus)

**Ort:** `Slur::Slide` am Kern `lipReed`; Artikulation *Slide* an Blech-Noten.

**Heutiger Wortlaut (Konzept, Zeile 34m-10h):** „Glissando der Posaune über den Zug“; für Trompete und Alphorn steht nichts.

**Problem:** An der Posaune ist *Slide* klar, solange der Zug reicht. An fester Bohrung gibt es nur das Lippenglissando über die
Naturtöne; das Modell kann es aufwärts und in der Höhe, in der Tiefe reißt es ab.

- **a (Empfehlung): Lippenglissando, mit benannten Grenzen.** „An Trompete und Alphorn gleitet bei *Slide* die Lippe über die
  Naturtöne auf die Zielnote und kommt an ihrem Anfang an; Dauer *Slide time* in ms je Halbton (Vorgabe 50, wenigstens 25 — damit an der Trompete abwärts bis −18 dB Mulde), frühestens
  ab dem vorigen Wechsel. An der Posaune gleitet der Zug (gestimmte Lage, sonst Ausweichlage); reicht er nicht, bindet sie wie
  *Legato*. Abwärts auf Naturtöne unter dem 6. reißt das Lippenglissando ab — bekannte Abweichung mit Wert im Test.“
- **b: nur an der Posaune.** „*Slide* gibt es nur an Instrumenten mit Zug; an Trompete und Alphorn zeigt der Editor es nicht, eine
  übernommene Note bindet wie *Legato*.“
- **c: an fester Bohrung nur, wo es trägt.** „Wie a, aber abwärts unter dem 6. Naturton bindet der Kern wie *Legato*.“

| | a | b | c |
|---|---|---|---|
| Trompete, 50 ms je Halbton (Oktave 600 ms): Mulde tiefste auf / ab, Abriss | −0,5 / −18,0 dB, 0 von 12 | kein Glissando | wie a |
| Alphorn aufwärts, 600 ms: Mulde Median / tiefste, Abriss | −2,7 / −9,5 dB, 0 von 12 | kein Glissando | wie a |
| Alphorn abwärts, 600 ms | −24,0 / −42,2 dB, 5 von 12 Abriss (54 → 42: 1,2 s ohne Ton) | — | 66 → 54 −12 dB, 70 → 61 −2 dB; die übrigen als Legato (Mulde ≥ −5 dB, auf den 2. Naturton −18 dB) |
| Posaune über den Zug, 150–600 ms: Mulde tiefste, Abriss | −1,4 dB, 0 von 99 | dasselbe | dasselbe |
| Posaune, Zug reicht nicht | Legato | Legato | Legato |
| gilt, was an der Note steht | ja, mit Abriss in der Tiefe | — | nein: dieselbe Angabe klingt je Lage anders |

*Warum die Empfehlung:* Den Ausschlag gibt, dass a das Instrument so rechnet, wie es ist — das Lippenglissando ist an allen dreien
eine belegte Spielweise (Boutin 2020), und wo das Modell es nicht trägt, zeigt ein Wert im Test, wie weit es fehlt, statt es zu
verdecken. Für b spricht, dass nichts ausgeliefert wird, was reißen kann; es wiegt weniger, weil die Trompete in allen und das
Alphorn aufwärts in allen gerechneten Fällen ohne Abriss gleitet und b das wegnähme. Für c spricht der durchgehende Ton in jeder
Lage; es wiegt weniger, weil ein stiller Wechsel der Spielweise je nach Lage schwerer zu verstehen ist als ein benannter Mangel,
und weil die Grenze „6. Naturton“ an acht Paaren abgelesen, nicht hergeleitet ist. Die Empfehlung kippt zu c, wenn der Abriss im
Hörtest als Fehler statt als Grenze des Instruments gehört wird; zu b, wenn *Slide* an Trompete und Alphorn gar nicht gewünscht
ist. Die Ursache (die Lippe trägt zwischen tiefen Resonanzen nicht) bleibt in jedem Fall als offener Punkt stehen.

**Programmläufe nach dem Entscheid:** keine in dieser Sitzung. Im Bau (Opus): je Runde der Probe 15–25 s Rechnung und 4–5 min
Auswertung (gemessen, 1.800 Läufe); Bezug schreiben und enger Satz je Compiler wie in S293 (5 min und 7–18 min, gemessen); Loop-Werte
mit ganzen Stücken 16 min (gemessen). Für BH2 b / c und BH3 c kämen je eine Runde der Probe dazu, mehr nicht.

## 12. Entscheide (S294)

Patrik, 2026-12-20: „Alle nach Empfehlung“.

- ✅ **BH1 a:** *Legato* bindet ohne Zunge. *Soft tongue* ist eine neue Artikulation an der Note (`Slur::Soft`): der Blasdruck sinkt
  am Wechsel kurz ab (Werte des Instruments, Vorgabe 50 % über 60 ms). An der Posaune bekommt auch *Legato* einen leichten Stoß, wo der
  Zug läuft (Vorgabe 30 %; 0 = ohne). *Slide* ist das Glissando. Die Tiefen sind Annahmen und im Creator stellbar.
- ✅ **BH2 a:** Die Lippe springt in beiden Richtungen auf die gestimmte Lippe der neuen Note; die Dauer des Übergangs ergibt die
  Rechnung. Abwärts schneller als gemessen: bekannte Abweichung.
- ✅ **BH3 a:** An Trompete und Alphorn ist *Slide* das Lippenglissando (*Slide time* je Halbton, Vorgabe 50 ms, wenigstens 25),
  an der Posaune das Glissando über den Zug (gestimmte Lage, sonst Ausweichlage; reicht er nicht, wie *Legato*). Der Abriss abwärts auf
  Naturtöne unter dem 6. bleibt als bekannte Abweichung mit Wert im Test.
