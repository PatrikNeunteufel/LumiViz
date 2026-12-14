# Herleitung Klasse 7: Alphorn — zweite Spitze (LR11-1 a) und modaler Resonator je Rate (RT1 a)

> **Sitzung:** LumiViz S273, Seitensitzung (Fable), 14.12.2026  
> **Auftrag:** LR11-1 a (Ursache der zweiten Spitze, LR11 neu vorlegen), RT1 a (Alphorn bei 96 kHz, Kipppunkt „modaler
> Resonator nicht für jede Rate“)  
> **Vorarbeiten:** [Herleitung S250](2026-12-07_S250_herleitung.md) §4, §6, §9.4, §10.2; Konzept
> `docs/audio/Instrumente_IC_Konzept.md` §6; Bericht 42 der Werkbank
> ([recherche/2026-12-07_S273_alphorn_tiefe_naturtoene_werkbank.md](recherche/2026-12-07_S273_alphorn_tiefe_naturtoene_werkbank.md));
> Messfall [proben/2026-12-14_S273_rate_blech.md](proben/2026-12-14_S273_rate_blech.md)  
> **Programmcode der App:** nicht geändert. Gerechnet an einem Schnappschuss des Arbeitsstands (09315c6b mit den
> Änderungen der Hauptsitzung S273), Proben unter `proben/2026-12-14_S273_alphorn_*` mit Ausgabe daneben, gebaut mit
> [`…_alphorn_bau.bat`](proben/2026-12-14_S273_alphorn_bau.bat).

## 0. Kurzfassung

1. **96 kHz: die Ursache ist der Ausgang, nicht der Resonator der Eingangsimpedanz.** Am Druck im Kessel schwingt das
   Alphorn bei 96 kHz wie bei 48 kHz (höchstens 2,5 Cent, Pegel +0,0 … +0,4 dB, 58 von 60 Fällen stehen). Der
   Ausgangsfilter (LR27 a: Bank bis 6 kHz und FIR) hat bei jeder Rate **1024 Takte** und wird **nur bis 20 kHz**
   angepasst: bei 96 kHz sind 1024 Takte 10,7 statt 21,3 ms, er verfehlt im Band um bis zu 2,9 dB und liegt über
   20 kHz **68–84 dB** über dem Ziel. Das gibt die +5 … +30 dB und die falschen Töne (der Tonhöhenmesser greift Ultraschall).
   Mit **FIR fester Dauer (1024 · Rate / 48 kHz Takte) und Anpassung bis 0,47 · Rate** trifft der Filter 0,33 dB im Band
   und 0,00 dB bis 44 kHz; das Alphorn steht dann bei 44,1 / 96 / 192 kHz auf 1,1 / 2,4 / 3,5 Cent und
   −0,1 … +0,9 dB an 48 kHz. **Der modale Resonator lässt sich für jede Rate entwerfen — der Kipppunkt von RT1 a greift
   nicht.**
2. **Nebenbefunde 96 kHz:** (a) auch bei 48 kHz liegt der heutige Ausgang zwischen 20 und 24 kHz 6–16 dB über dem Ziel;
   (b) der Realteil der Modensumme über dem Band der 32 Pole (über 1,5 kHz) ist ein Rest der Abtastung, Δt · Σ Re g —
   0,51 MΩ bei 48 kHz, 0,26 MΩ bei 96 kHz; die genaue Impedanz hat dort im Mittel 1,37 MΩ (1,5–20 kHz), etwa den
   Wellenwiderstand am Kesselrand (1,62 MΩ).
3. **Die zweite Spitze liegt nicht „falsch“.** Gegen die eigene Reihe (Median f/n der Spitzen 3–12) liegt sie im Modell
   bei **−86,8 Cent**, in Marcinnòs FEM bei −68,1, am gemessenen Waldhorn (Watts) bei −77. Mit den Bedingungen der FEM
   (verlustfrei, c 340, Schallwand, ungestreckt) gibt die Bohrung des Kerns **−69,2** — 1 Cent an der FEM. Der Abstand
   zerfällt in die Wandverluste (≈ −4, die FEM hat keine), die Schallwand der FEM (≈ −9, ein Alphorn hat keine) und
   die Streckung ohne Mundstück (≈ −5). Die „−115 Cent“ aus LR11 a sind ein anderes Maß (gegen n · Fis1 bei der Bohrung
   von S251); heute sind es −100,6 gegen n · Fis1, davon −13,8 die Lage der ganzen Reihe.
4. **Woran die Spitze hängt:** an den zwei Größen der Bohrung, die keine Quelle festlegt — **Form des Kessels** (Schneider
   nennt nur Tiefe 23 mm und Weite 18 mm; Kegel 2,6 cm³, Napf 3,5 cm³) und **Ort der Verlängerung auf Fis** (Marcinnòs
   Tab. 3 ergibt 3,24 m, ein Fis-Horn 3,40–3,47 m). Je nach Ort liegt S2 zwischen −100 und +1 Cent.
5. **Gestimmt über den ganzen Umfang** (zehn Bohrungen durch den Stimmer des Kerns): nur **Kessel als Napf mit der
   Verlängerung in Kegel 1** bringt den zweiten Naturton nahe an die Reihe (**−11,9 / −9,6 / −2,2 Cent**), hält alle
   anderen auf ±10 (19 / 20 / 20 von 20, alle stehen), Lautheit der Naturtöne 3–16 **21,3–21,6 LU**, Länge **3,422 m**;
   dafür steigt die Schwelle oben auf das Doppelte (17,5 statt 8,3 Pa/Hz am 21.). Schneider beschreibt genau diese
   Richtung für ein großes Mundstück. Heute: 19 / 19 / 19, zweiter Naturton −57,6 / −70,7 Cent, 23,7–24,2 LU.

## 1. 96 kHz: was am Alphorn nicht hält

### 1.1 Der Resonator der Eingangsimpedanz je Rate

Probe [alphorn_rate_z](proben/2026-12-14_S273_alphorn_rate_z.cpp) ([Ausgabe](proben/2026-12-14_S273_alphorn_rate_z.txt)):
wie `bereiteBei` 32 Pole aus der Übertragung bis 1490,5 Hz, Residuen von 30 Hz bis zum letzten Pol, je Rate.

| Rate | Σ 2·Re g | Durchgriff D | Re Z_d bei 20 kHz | Spitzen 1–22 gegen genau |
|---|---|---|---|---|
| 44,1 kHz | 4,85·10¹⁰ | 1,099 MΩ | 0,553 MΩ | ≤ 2,84 Cent, −2,8 … −7,5 % |
| 48 kHz | 4,86·10¹⁰ | 1,013 MΩ | 0,509 MΩ | gleich |
| 96 kHz | 4,95·10¹⁰ | 0,515 MΩ | 0,259 MΩ | gleich |
| 192 kHz | 4,99·10¹⁰ | 0,260 MΩ | 0,131 MΩ | gleich |

- Die angepassten Residuen sind fast von der Rate unabhängig (sie sind die Residuen der kontinuierlichen Pole). In der
  abgetasteten Form Δt · Σ g / (1 − p z⁻¹) + konj. bleibt über dem Band ein reeller Rest ≈ Δt · Σ Re g = D / 2. Er
  halbiert sich mit doppelter Rate. Im Band 30 Hz–1,5 kHz gleicht die Anpassung ihn aus (Spitzen bei jeder Rate gleich).
- Genaue Impedanz über dem Band ([alphorn_realteil](proben/2026-12-14_S273_alphorn_realteil.txt)): Mittel Re Z
  0,53 MΩ (1,5–6 kHz), 1,37 MΩ (1,5–20 kHz), 1,64 MΩ (6–20 kHz); Wellenwiderstand am Kesselrand (r 9 mm) 1,62 MΩ.
  Der heutige Rest (0,51 MΩ) ist also nicht die Physik, sondern ein Zufall der Rate 48 kHz.

### 1.2 Kessel oder Ausgang?

Probe [alphorn_rate_ton](proben/2026-12-14_S273_alphorn_rate_ton.cpp): das gestimmte Alphorn (Stimmung aus
`werte/blech_ic.txt`), jede Taste bei pp / mf / ff, Dauerton wie der Messfall `LUMIVIZ_34M9_RATE`, einmal am Ausgang
([Ausgabe](proben/2026-12-14_S273_alphorn_rate_ton_ausgang.txt); erste Fassung der Probe, ohne die Zeile 192 kHz wie
der Kern), einmal am Druck im Kessel ([Ausgabe](proben/2026-12-14_S273_alphorn_rate_ton_kessel.txt)).

| Fall | am Ausgang: steht, ±10, Abweichung von 48 kHz, Pegel | am Kessel: dasselbe |
|---|---|---|
| 96 kHz wie der Kern | 57 / 60, 34, 1202,6 Cent, +5,1 … +30,4 dB | 58 / 60, 55, **2,5 Cent, +0,0 … +0,4 dB** |
| 96 kHz, Realteil über dem Band fest 0,509 MΩ | 56 / 60, 34, 1202 Cent, −0,1 … +30 dB | 59 / 60, 56, 1,9 Cent, −0,1 … +0,1 dB |
| 192 kHz wie der Kern | – | 58 / 60, 55, 3,5 Cent, +0,0 … +0,5 dB |
| 44,1 kHz wie der Kern | 60 / 60, 57, 0,7 Cent | 60 / 60, 57, 0,6 Cent |

- **Die Schwingung hält bei jeder Rate.** Was der Messfall meldet, entsteht hinter der Lippe.
- Am Ausgang bei 96 kHz stimmen die Teiltöne bis 20 kHz mit 48 kHz überein (Taste 49 mf −10,2 gegen −10,3 dB), der
  ganze Pegel liegt 13 dB darüber: die Energie sitzt über 20 kHz.
- Die beiden Tasten, die am Kessel bei 96 kHz nicht stehen, sind Taste 64 (7. Naturton) pp und ff mit +3,2 / +3,5 Cent
  — der Ton ist da, die Streuung der Rahmen liegt knapp über 5 Cent (bei 48 kHz knapp darunter). Mit festem Realteil
  bleibt nur ff.

### 1.3 Der Ausgangsfilter je Rate

Probe [alphorn_ausgang](proben/2026-12-14_S273_alphorn_ausgang.cpp) ([Ausgabe](proben/2026-12-14_S273_alphorn_ausgang.txt)):
Bank (113 Pole bis 6 kHz) und FIR gemeinsam an das Ziel `AbstrahlungJeFluss` (LR26 a, LR27 a).

| Rate, FIR, angepasst bis | Fehler 30 Hz–20 kHz (größter / rms) | über 20 kHz gegen das Ziel | Energie über / unter 20 kHz: Ziel, Filter |
|---|---|---|---|
| 48 kHz, 1024, 20 kHz (heute) | 0,33 / 0,022 dB | **+6 … +16 dB** (21–23,5 kHz) | −10,6 / +4,9 dB |
| 96 kHz, 1024, 20 kHz (heute) | **2,86 / 1,06 dB** | **+68 … +84 dB** | −3,2 / +72,1 dB |
| 96 kHz, 1024, 45 kHz | 2,89 / 1,17 dB | −2 … +1 dB, bei 47 kHz +75 | −3,2 / +68,9 dB |
| 96 kHz, 2048, 20 kHz | 0,33 / 0,022 dB | +10 … +15 dB | −3,2 / +10,8 dB |
| **96 kHz, 2048, 45 kHz** | **0,33 / 0,023 dB** | **0,00 dB bis 44 kHz** | −3,2 / −1,9 dB |
| 192 kHz, 4096, 20 kHz | 0,33 / 0,022 dB | +14 … +25 dB | −0,8 / +17,0 dB |

- **Zwei Fehler, beide in `bereiteBei`:** die Länge des FIR in Takten statt in Zeit (`kAusgangFirTakte = 1024` bei jeder
  Rate), und die Grenze der Anpassung fest bei 20 kHz (`passeAusgang`, Vorgabe `bisHz`). Über der Grenze ist der Filter
  frei; bei 48 kHz fällt das wenig auf (4 kHz Band), bei 96 kHz liegen 28 kHz frei.
- 1024 Takte bei 96 kHz reichen auch im Band nicht (2,9 dB): die Antwort des Bechers braucht rund 21 ms.

### 1.4 Der Weg für jede Rate am ganzen Ton

Probe [alphorn_rate_weg](proben/2026-12-14_S273_alphorn_rate_weg.cpp) ([Ausgabe](proben/2026-12-14_S273_alphorn_rate_weg.txt)),
gestimmt bei 48 kHz, nicht neu gestimmt, am Ausgang wie der Messfall; **a** = FIR 1024 · Rate / 48 kHz Takte, Ausgang
bis 0,47 · Rate; **a+K** = dazu der Realteil über dem Band fest 0,509 MΩ (Residuen an Z − K, K als Pol 0).
Rechenzeit: Taste 66 mf, 12 s, ein Thread, Bibliotheken **ohne AVX** gebaut (der Kern mit AVX hat bei 48 kHz 1,0 %).

| Fall | steht | ±10 Cent | gegen 48 kHz heute | Pegel | Rechenzeit (ohne AVX) |
|---|---|---|---|---|---|
| 48 kHz heute | 60 / 60 | 57 | – | – | 1,46 % |
| 44,1 kHz a | 60 / 60 | 57 | 1,1 Cent | −0,11 … +0,00 dB | 1,25 % |
| 48 kHz a | 60 / 60 | 57 | 1,1 Cent | −0,00 … +0,01 dB | 1,41 % |
| 96 kHz a | 58 / 60 | 55 | 2,4 Cent | −0,01 … +0,61 dB | 4,93 % |
| 192 kHz a | 58 / 60 | 55 | 3,5 Cent | −0,01 … +0,89 dB | 16,66 % |
| 44,1 kHz a+K | 60 / 60 | 57 | 1,0 Cent | −0,07 … +0,02 dB | 1,28 % |
| 48 kHz a+K | 60 / 60 | 57 | 1,1 Cent | −0,00 … +0,00 dB | 1,44 % |
| 96 kHz a+K | 59 / 60 | 56 | 1,9 Cent | −0,11 … +0,31 dB | 4,89 % |
| 192 kHz a+K | 59 / 60 | 56 | 2,7 Cent | −0,15 … +0,44 dB | 16,72 % |

- Die ±10 Cent fehlen bei 96 kHz an Taste 42 (bekannt) und an Taste 64 (Streuung knapp über 5 Cent, §1.2).
- **Rechenzeit:** bei 96 kHz das 3,4-Fache von 48 kHz (doppelte Rate, doppelt so langes FIR), mit AVX also rund 3,4 %
  (unter 4,6 %); bei 192 kHz rund das 11-Fache. Ein FIR in Blöcken über die FFT spräche das an; nicht gerechnet,
  192 kHz liefert die App heute nicht.
- „48 kHz a“ ändert nur den Ausgang über 20 kHz: die Abdrücke des Alphorns in `werte/blech_ic.txt` und die Klangfassung
  wären neu zu schreiben.

### 1.5 Der Realteil über dem Band: welcher Wert

Probe [alphorn_realteil](proben/2026-12-14_S273_alphorn_realteil.cpp): bei 48 kHz, Ausgang a, ohne neu zu stimmen:

| Realteil über dem Band | K | gegen heute | Pegel |
|---|---|---|---|
| 0,509 MΩ (= heute bei 48 kHz) | 0,003 MΩ | 0,0 Cent | ±0,00 dB |
| 1,0 MΩ | 0,510 MΩ | 2,4 Cent | −0,65 … +0,01 dB |
| 1,5 MΩ | 1,027 MΩ | 4,5 Cent | −1,63 … −0,05 dB |

Neu gestimmt mit 1,369 MΩ (Mittel der genauen Impedanz 1,5–20 kHz): siehe §3.3.

## 2. Die zweite Spitze

### 2.1 Mass

Wie Watts (Bericht 42): R = Median von f_n / n über die Spitzen 3–12, **S2 = Cent(f₂, 2R)**, S3 = Cent(f₃, 3R). Das Mass
hängt nicht an der Länge, nur an der Form der Bohrung. Marcinnò Tab. 2 (Horn 3, FEM): R(3–11) = 48,943 Hz, **S2 = −68,1**.

### 2.2 Zerlegung: Modell gegen FEM

Probe [alphorn_spitze2](proben/2026-12-14_S273_alphorn_spitze2.cpp) ([Ausgabe](proben/2026-12-14_S273_alphorn_spitze2.txt)),
Rechenweg `gemeinsam/Rohr` wie im Kern; Spitzen auf 0,1 Hz mit Parabel.

| Bohrung | S2 | S3 | Spanne 3–16 | gegen FEM je Spitze 2–11 (Cent) |
|---|---|---|---|---|
| heute (Schneider-Kegel, gestreckt, Verluste, Silva) | **−86,8** | −14,0 | 41,3 | – |
| ohne Verluste | −82,7 | −11,9 | 47,7 | – |
| ungestreckt (3,275 m) | −81,6 | −9,5 | 51,4 | – |
| ungestreckt, verlustfrei, c 340, ρ 1,225 (wie die FEM) | −77,8 | −6,9 | 57,7 | +13 +16 +16 +24 +20 +29 +37 +38 +20 +9 |
| dasselbe, geflanscht (wie die Schallwand der FEM) | **−69,2** | +1,0 | 61,8 | +9 +11 +11 +17 +10 +14 +22 +22 +7 −4 |
| FEM-Fall, Mundstück Werkbank b, geflanscht | −66,7 | +1,5 | 26,3 | +6 +6 +3 +8 +1 +7 +15 +17 +5 +2 |
| FEM-Fall, Kessel als Napf, geflanscht | −64,4 | +5,1 | 70,9 | +7 +9 +7 +12 +4 +7 +11 +7 −17 −32 |
| Messort R1 (ohne Mundstück) | −114,7 | −37,3 | 64,1 | – |
| Messort an der Seele (ohne Kessel) | −106,7 | −31,7 | 49,9 | – |
| Becher nicht gestreckt | −87,7 | −17,2 | 43,2 | – |
| geflanscht statt Silva | −78,5 | −6,0 | 44,7 | – |

- **Mit den Bedingungen der FEM trifft die Bohrung des Kerns die FEM auf 1 Cent** (−69,2 gegen −68,1). Der Abstand
  heute −86,8 gegen −68,1 = −18,7 Cent: Wandverluste ≈ −4 (die FEM ist verlustfrei; die Verluste senken die tiefen
  Spitzen stärker), Schallwand der FEM ≈ −9 (Marcinnò rechnet mit einer Wand am Becher; ein gespieltes Alphorn hat
  keine, der Abschluss nach Silva ist hier richtig), Streckung ≈ −5 (Kegel und Becher werden verlängert, das Mundstück
  nicht).
- **Messort:** die FEM rechnet am Eintritt des Mundstücks (Marcinnò S. 2, 5: „input impedance evaluated at the
  mouthpiece“, Normalgeschwindigkeit an der Eintrittsfläche), Watts am Rand des Mundstücks, der Kern ebenso. Ohne Kessel
  oder an R1 läge S2 bei −107 / −115 — **die „115 Cent“ aus LR11 a entsprechen zufällig dem Messort R1**; der Kern misst
  richtig am Rand.
- Die Spitzen der FEM liegen gleichmäßiger, wenn das Mundstück mehr Volumen hat (Werkbank b, Napf): Marcinnòs gemessenes
  Mundstück hat vermutlich einen weiteren Kessel als der Kegel nach Schneider. Für S2 trägt das an Marcinnòs Bohrung
  2–5 Cent.

### 2.3 Wo die Verlängerung auf Fis sitzt

Marcinnòs Tab. 3 mit Becher Abb. 3b und Mundstück ergibt 3,275 m und eine Reihe +128 Cent über Fis — dieselbe Lücke hat
die FEM gegen die gespielten Töne (+95, Werkbank S202). Wo die fehlenden rund 0,18 m sitzen, sagt keine Quelle; LR3 a
streckt alle Kegel und den Becher gleich. Probe [alphorn_geometrie](proben/2026-12-14_S273_alphorn_geometrie.cpp)
([Ausgabe](proben/2026-12-14_S273_alphorn_geometrie.txt)): je Ort die Länge so gesucht, dass der Median f_n/n der Spitzen
3–12 derselbe ist wie heute (45,882 Hz):

| Ort der Verlängerung | Länge ohne Mundstück | S2 | S3 | Spanne 3–16 |
|---|---|---|---|---|
| gleichmäßig (heute) | 3,457 m | −86,8 | −14,0 | 41,3 |
| nur Kegel 1 (am Mundrohr) | 3,453 m | −81,7 | −47,8 | 57,4 |
| Kegel 1 und 2 | 3,457 m | −100,1 | −22,6 | 41,8 |
| Zylinder am Mundrohr (LR3 b) | 3,434 m | +1,1 | −0,7 | 58,5 (Spitzen 4–5 −48 / −41) |
| Kegel 4 und Becher | 3,458 m | −77,0 | +2,0 | 46,2 |
| Schablone Abb. 3a (L2 940, L3 825), Rest gleichmäßig | 3,462 m | −95,7 | −18,5 | 44,4 |
| Schablone, Rest am Becher | 3,463 m | −96,8 | −12,4 | 46,6 |
| Kessel als Napf, gleichmäßig | 3,440 m | −79,2 | −7,3 | 52,7 |
| **Kessel als Napf, nur Kegel 1** | **3,422 m** | **−66,3** | −31,0 | 49,1 |
| Kessel als Napf, Rest am Becher | 3,443 m | −71,2 | +7,3 | 56,7 |

- Die einzige belegte Lesart (Schablonenlängen, Werkbank S202 [abgelesen, Zuordnung unsicher]) senkt S2 weiter.
- **Kessel:** Schneider S. 15 nennt Tiefe 23 mm, Weite 18 mm, Engnis 4,8 mm über 15 mm, und zwei Formen — „kelchförmig
  (Champagnerglas)“ und „kesselförmig (Cognacglas)“. Die Skizze S. 15 (am Seitenbild bei 300 dpi gelesen) zeigt eine
  Kelchform: auf halber Tiefe rund 0,70 der Randweite (Kegel 0,65, Napf 0,80). Der Kegel heute (2,6 cm³) liegt also
  an der Skizze; der Napf (Paraboloid r = 2,4 + 6,6 · √(1 − x / 23 mm), 3,5 cm³) ist die andere Form, die Schneider
  nennt. Schneider S. 15 weiter: ein großes Mundstück gibt „gutes Spielen in tiefer Tonlage (Bass-C)“ (dem zweiten
  Naturton), „dafür … etwas mehr Mühe in den hohen Tonlagen“ [wörtlich].

## 3. Gestimmt über den ganzen Umfang

Probe [alphorn_stimmen](proben/2026-12-14_S273_alphorn_stimmen.cpp) ([Ausgabe](proben/2026-12-14_S273_alphorn_stimmen.txt)):
jede Bohrung aus §2.3 durch den Stimmer des Kerns (`blechStimmung`, 34m-7d, BS2 a), dann jede Taste 42–83 bei pp / mf / ff
über den Kern mit ihrer Stimmung; Cent gegen n · Fis1 aus dem Stimmer, Schwelle S, Lautheit K in 1 m über
`dauertonPegel` (BD2 a). Die heutige Bohrung trifft den Messfall S270 (19 / 19 / 19, 23,7 / 23,7 / 24,3 LU).

### 3.1 Übersicht

| Bohrung | ±10 Cent pp / mf / ff (von 20) | 2. Naturton pp / mf / ff | 3. | Lautheit 3–16 pp / mf / ff | S / f an 5–12 | S / f an 17–21 | Länge |
|---|---|---|---|---|---|---|---|
| **heute** | 19 / 19 / 19 | −57,6 / – / – (−70,7 nach Messfall) | −0,2 | 23,7 / 23,7 / 24,2 LU | 4,5–13,2 Pa/Hz | 3,6–8,3 | 3,457 m |
| nur Kegel 1 | 18 / 18 / 18 | −33,3 / −33,8 / −34,2 | −14,0 | 23,5 / 23,6 / 23,4 | 3,5–15,1 | 3,5–8,4 | 3,453 m |
| Kegel 1 und 2 | 19 / 19 / 19 | steht nicht | −0,5 | 21,4 / 24,3 / 25,3 | 4,7–14,7 | 3,5–8,5 | 3,457 m |
| Zylinder am Mundrohr | 19 / 18 / 19 | +0,8 / +12,0 / +1,8 | −0,0 | **41,9 / 42,6 / 38,4** | 1,8–68 | 3,8–8,1 | 3,434 m |
| Kegel 4 und Becher | 18 / 18 / 18 | −52,6 / −54,7 / −55,7 | +0,1 | 18,5 / 20,5 / 21,0 | 4,3–9,8 | 3,6–8,1 | 3,458 m |
| Napf, gleichmäßig | 19 / 19 / 19 | −53,9 / −53,4 / −57,5 | −0,0 | 20,0 / 23,6 / 23,5 | 3,0–9,8 | 5,0–16,3 | 3,440 m |
| **Napf, nur Kegel 1** | **19 / 20 / 20** | **−11,9 / −9,6 / −2,2** | −0,5 | **21,6 / 21,4 / 21,3** | **3,2–9,8** | **4,8–17,5** | **3,422 m** |
| Napf, Rest am Becher | 18 / 18 / 18 | −45,6 / −47,9 / −48,7 | +2,5 | **12,7 / 14,0 / 14,6** | 2,9–8,1 | 5,0–16,1 | 3,443 m |
| Schablone, Rest gleichmäßig | 19 / 19 / 18 | steht nicht | −7,4 | 22,9 / 23,3 / 24,5 | 4,4–12,7 | 3,6–8,4 | 3,462 m |
| Schablone, Rest am Becher | 19 / 19 / 19 | steht nicht | −3,1 | 23,4 / 23,8 / 24,0 | 4,3–12,9 | 3,6–8,3 | 3,463 m |

- Verfehlt (außer dem 2.): „nur Kegel 1“ der 3. (−14), „Kegel 4 und Becher“ und „Napf, Rest am Becher“ der 5. (+10,7 /
  +11,8), „Zylinder“ der 9. (steht nicht), die Schablone im ff den 3. (−10,8).
- **Napf, nur Kegel 1**: jede Taste steht bei jeder Stärke; ±10 Cent außer dem 2. im pp (−11,9). Die Schwelle an den
  Naturtönen 5–12 liegt in der gemessenen Spanne (Trompete 4–8, Tenorposaune 8–11 Pa/Hz; heute bis 13,2), an 17–21
  steigt sie auf 4,8 / 6,6 / 9,1 / 12,7 / 17,5 Pa/Hz (heute 3,6 … 8,3) — am 21. 17 kPa im mf-Bezug. Pegel: Lautheit über
  alle 20 Tasten 25,9 / 28,9 / 27,0 LU (der 2. Naturton am unteren Rand), heute 34,9 / 23,7 / 24,2 (pp mit dem 2., mf
  und ff ohne ihn, weil er dort nicht steht).
- Die Lautheit misst hier `dauertonPegel` über die Dauertöne; der Wächter LP3 a (LR21 a) misst anders (jede dritte
  Taste, Momentary, Stufe −3). Nach diesem Mass liegt auch die heutige Bohrung über 22 LU (wie im Messfall S270).

### 3.2 Was der 2. Naturton gegen außen heißt

Schneider S. 39 (Bericht 42): der gespielte 2. Naturton liegt an vier Hörnern −33 / −24 / +21 / +42 Cent gegen den
Median der Töne 4–12, Mittel +2. Heute spielt das Modell −58 … −71 — außerhalb aller vier. Napf mit Kegel 1 spielt
−12 … −2 — mitten in der Streuung. Das Waldhorn (Watts −77 an der Spitze) und Marcinnòs FEM (−68 an der Spitze,
Bohrung ohne Fis-Länge) liegen an der **Spitze**; der gespielte Ton liegt darüber (Boutin 2020: „a little above“, bis
rund +70 Cent hochgetrieben). Am Modell spielt die Lippe den 2. Naturton heute +25 Cent über der Spitze, mit dem Napf
und Kegel 1 (S2 −66) rund +55.

### 3.3 Realteil über dem Band, neu gestimmt

Neu gestimmt hält die heutige Bohrung mit 1,37 MΩ jede Zielgröße (Nachtrag §5).

## 4. Vorlagen

### RT2 — Der Ausgang des modalen Resonators je Rate

**Ort:** `projects/libs/InstrumentModels/src/blech/Blech.cpp`, `bereiteBei` (`kAusgangFirTakte`, Aufruf
`passeAusgang(…, rate)` mit der Vorgabe `bisHz = 20000`).

**Heute:** „LR27 a: der Ausgang des modalen Resonators aus den Polen bis 6 kHz und einem FIR mit 1024 Takten“, angepasst
bis 20 kHz, bei jeder Rate.

**Problem:** bei 96 kHz ist das FIR halb so lang in Zeit (10,7 ms) und über 20 kHz frei: Fehler im Band bis 2,9 dB, über
20 kHz +68 … +84 dB. Das ist die ganze bekannte Abweichung „Alphorn bei 96 kHz“ aus RT1 a. Auch bei 48 kHz liegen
20–24 kHz 6–16 dB zu hoch.

- **a (Empfehlung):** „Das FIR des Ausgangs hat eine feste Dauer, 1024 Takte bei 48 kHz (21,3 ms), also
  round(1024 · Rate / 48 000) Takte; Bank und FIR werden bis 0,47 · Rate angepasst.“ — 96 kHz: 0,33 dB im Band, 0,00 dB
  bis 44 kHz, Ton 2,4 Cent / +0,6 dB an 48 kHz; Rechenzeit bei 96 kHz das 3,4-Fache (mit AVX rund 3,4 %). Bei 48 kHz
  ändert sich nur der Ausgang über 20 kHz (Abdrücke des Alphorns und Klangfassung neu).
- **b:** „Das FIR bleibt bei 1024 Takten, angepasst bis 20 kHz; über 20 kHz wird der Ausgang durch einen Tiefpass
  begrenzt.“ — im Band bleibt bei 96 kHz 2,9 dB Fehler (§1.3, FIR 1024): verfehlt die Grenze der Anpassung aus LR27 a
  (0,18 dB). Nicht weiter gerechnet, weil schon das Band nicht hält.

*Warum die Empfehlung:* Die Antwort des Bechers ist eine Zeit (rund 21 ms), keine Zahl von Takten; nur ein FIR fester
Dauer trifft sie bei jeder Rate (2,9 dB gegen 0,33 dB). Die Anpassung bis 0,47 · Rate legt den ganzen Bereich fest, den
die Rate trägt — sonst entsteht über der Grenze, was der Löser frei lässt. Für b spricht nur die gleiche Rechenzeit; sie
wiegt nicht, weil b das Band verfehlt und 96 kHz mit a unter der Grenze von 4,6 % bleibt. Kipppunkt: soll die App 192 kHz
liefern (16,7 % ohne AVX), braucht das FIR eine Faltung in Blöcken über die FFT — das ist dann eine eigene Frage, nicht
ein Grund gegen a.

### RT3 — Der Realteil der Eingangsimpedanz über dem Band der Pole

**Ort:** `bereiteBei` (`passeResiduen` an `eingangsImpedanz`, 30 Hz bis zum 32. Pol).

**Heute:** die Residuen werden an Z angepasst; über 1,5 kHz bleibt Re Z_d ≈ Δt · Σ Re g (0,51 MΩ bei 48 kHz, 0,26 bei
96, 0,13 bei 192 kHz).

**Problem:** der Wert über dem Band hängt an der Rate und ist bei keiner Rate die Physik (genau 1,37 MΩ im Mittel
1,5–20 kHz). Die Wirkung ist klein: am Kessel 2,5 Cent bei 96 kHz, 3,5 Cent bei 192 kHz.

- **a (Empfehlung, Zahlen der Neustimmung im Nachtrag §5):** „Die Residuen werden an Z − K angepasst und K als reeller
  Anteil dazugenommen, so dass der Realteil über dem Band bei jeder Rate das Mittel der genauen Impedanz von 1,5 bis
  20 kHz ist (1,37 MΩ); danach wird das Alphorn neu gestimmt.“ — ohne neu zu stimmen 2,4–4,5 Cent, −0,7 … −1,6 dB an
  heute.
- **b:** „Wie a, aber mit dem heutigen Wert bei 48 kHz (0,509 MΩ) bei jeder Rate.“ — bei 48 kHz Bit für Bit fast
  gleich (K = 0,003 MΩ), 96 kHz 1,9 statt 2,4 Cent, kein neues Stimmen.
- **c:** „Wie heute (der Rest der Abtastung).“ — 96 kHz 2,4 Cent, 192 kHz 3,5 Cent.

*Warum die Empfehlung:* a macht den Resonator bei jeder Rate zu demselben Instrument und nimmt dafür den Wert, den die
Bohrung über dem Band wirklich hat; b und c behalten einen Zufall der Rate 48 kHz (b nur als Zahl festgeschrieben). Für
b spricht, dass nichts neu zu stimmen ist und der Ton gleich bleibt; das wiegt nicht, wenn a neu gestimmt alle Zielgrößen
hält (Nachtrag §5). Kipppunkt: verliert a nach dem Neustimmen eine Taste oder reißt die Lautheit, ist b die
richtigere Wahl, weil dann ein konstanter Realteil die Struktur der Impedanz über 1,5 kHz (Spitzen bis 2,5 MΩ) schlechter
trifft als gedacht und die Frage zu „mehr Pole oder ein angepasster Verlauf über dem Band“ wird.

### LR11-2 — Der zweite Naturton des Alphorns (LR11 neu)

**Ort:** Konzept §6, LR11 a / LR11-1 a; `Bohrungen.cpp`, `alphorn()` (Mundstück und Streckung).

**Heute (LR11 a, LR19 a):** „Taste 42 spielt den zweiten Naturton so hoch, wie die Lippe ihn stellt; die Abweichung ist
bekannte Abweichung mit Wert“ (−57,5 / −70,7 Cent); Mundstück nach Schneider mit dem Kessel als Kegel, alle Kegel und der
Becher gleich gestreckt (3,457 m).

**Problem:** Die Spitze 2 des Modells stimmt mit der FEM derselben Bohrung überein, wenn man deren Bedingungen nimmt
(§2.2) — die Ursache liegt nicht in einem Fehler des Rechenwegs. Sie hängt aber an zwei Größen, die keine Quelle
festlegt: Form des Kessels und Ort der Verlängerung auf Fis (S2 −100 … +1). Der gespielte 2. Naturton liegt heute
außerhalb aller vier Hörner Schneiders.

- **a (Empfehlung):** „Das Mundstück des Alphorns bekommt den Kessel als Napf (Schneiders Tiefe 23 mm und Weite 18 mm,
  Paraboloid, 3,5 cm³; Belegkraft: Form angenommen, Schneider S. 15 nennt sie); die Verlängerung auf Fis sitzt in Kegel 1
  (Faktor 1,458, Länge 3,422 m ohne Mundstück), die übrigen Kegel und der Becher nach Marcinnò Tab. 3 und Abb. 3b
  ungestreckt; der 2. Naturton wird ausgeliefert wie jeder andere, LR11 a entfällt.“ — 19 / 20 / 20 von 20 auf ±10
  (der 2. im pp −11,9), alle stehen, Lautheit 3–16 21,3–21,6 LU, Länge in der Herstellerspanne; Schwelle an 5–12 in der
  gemessenen Spanne, oben doppelt so hoch wie heute (17,5 Pa/Hz am 21.).
- **b:** „LR11 a bleibt: Kessel als Kegel, gleichmäßig gestreckt; der 2. Naturton als bekannte Abweichung mit Wert;
  Ursache dokumentiert (§2.2).“ — 19 / 19 / 19, zweiter Naturton −58 / −71, Lautheit 23,7–24,2 LU, Schwelle oben wie
  heute.
- **c:** „Kessel als Napf, Verlängerung an Kegel 4 und Becher.“ — Lautheit 12,7–14,6 LU (am besten), aber der 5.
  Naturton +11,8 und der 2. −46 … −49: 18 / 18 / 18.

*Warum die Empfehlung:* Gegen alle Zielgrößen gerechnet hält a mehr als b: den 2. Naturton in Schneiders Streuung statt
außerhalb, die Lautheit unter 22 LU statt darüber, die Länge in der Spanne, die Schwelle der mittleren Töne in der
gemessenen Spanne. Beide Bohrungen tragen dieselbe Zahl unbelegter Annahmen — b nimmt den Kegel als Kessel und die
gleichmäßige Streckung an, a den Napf und die Verlängerung am Mundrohr; b ist also nicht „belegter“, nur älter.
Schneider beschreibt die Folgen eines großen Mundstücks (leichter im Bass-C, schwerer oben) genau so, wie a sie zeigt.
Für b spricht: die Skizze S. 15 ist eher kelchförmig (näher am Kegel), und der Kipppunkt von LR11-1 a („erklärt ein
belegter Unterschied … liegt die Spitze nach den Quellen wirklich so tief, dann b“) ist dem Wortlaut nach erfüllt —
der Abstand zur FEM ist erklärt. Das wiegt weniger, weil die Lage der Spitze an Annahmen hängt, die die Quellen offen
lassen, und eine Annahme, die die gemessenen Spieltöne trifft, einer vorzuziehen ist, die sie um 60 Cent verfehlt. c
verliert den 5. Naturton. Kipppunkte: ein vermessenes Profil eines Alphorn-Mundstücks, das kelchförmig ist und dessen
Kessel unter 3 cm³ liegt (dann b); eine gemessene Eingangsimpedanz eines Fis-Alphorns; oder der Hörtest findet die
oberen Töne (17–21) zu schwer ansprechend.

## 5. Nachtrag: RT3 a neu gestimmt

Probe [alphorn_stimmen_hf](proben/2026-12-14_S273_alphorn_stimmen_hf.cpp) ([Ausgabe](proben/2026-12-14_S273_alphorn_stimmen_hf.txt)),
`PROBE_HF=1369000`, 48 kHz, Ausgang nach RT2 a (bis 22,56 kHz), jede Bohrung neu durch den Stimmer:

| Bohrung | ±10 Cent pp / mf / ff | 2. Naturton pp | Lautheit 3–16 | S am 21. | gegen §3.1 (Realteil heute) |
|---|---|---|---|---|---|
| heute | 19 / 19 / 19 | −58,6 | 23,7 / 23,7 / 24,2 LU | 8,75 kPa | gleich (−57,6; 8,03 kPa) |
| Napf, gleichmäßig | 19 / 19 / 19 | −53,7 | 23,7 / 23,9 / 23,7 LU | 18,0 kPa | Lautheit pp 20,0 → 23,7 |
| Schablone, Rest gleichmäßig | 19 / 19 / 18 | steht nicht | 23,6 / 24,1 / 25,2 LU | 8,87 kPa | gleich |

**RT3 a neu gestimmt hält an der heutigen Bohrung jede Zielgröße** (keine Taste verloren, Lautheit gleich, Schwelle +3 … +9 %).
Nicht gerechnet: RT3 a zusammen mit der Bohrung aus LR11-2 a (Napf, nur Kegel 1) — das gehört zum Bau, falls beide
gewählt werden (an „Napf, gleichmäßig“ stieg die Lautheit im pp um 3,7 LU).

## 6. Nachtrag S274: ZR1 a gerechnet

[proben/2026-12-14_S274_zr1.md](proben/2026-12-14_S274_zr1.md): RT3 a, LR11-2 a und RT2 a zusammen durch den Stimmer,
jede Taste bei 44,1 / 48 / 96 kHz. **RT3 a kippt an der Napf-Bohrung** (Taste 64 im pp steht bei keiner Rate, der 21.
im pp −26 Cent). Nachgerechnet die Lesart „mehr Pole“ aus dem Kipppunkt: Pole bis 6 kHz (113), darüber das Mittel der
genauen Re Z (1,67 MΩ) — jede Taste steht bei jeder Rate, der 2. Naturton liegt −18 / −20 / −21 Cent, Lautheit 3–16
21,2–21,4 LU, Rechenzeit +11 %. Die Lage des 2. Naturtons hängt am Realteil über dem Band; die −12 / −10 / −2 aus §3.1
gelten nur mit dem Rest der Abtastung bei 48 kHz. RT3 und LR11-2 sind mit diesen Zahlen neu vorgelegt (S274).

**Im Bau widerlegt (S274, Proben §4):** jeder feste Rest über dem Band (RT3 a wie RT3 d) macht die Modensumme nicht passiv —
er wirkt auch in den Tälern unter dem Band, wo die genaue Re Z viel kleiner ist (an der Napf-Bohrung −0,65 MΩ bei 5,6 kHz,
Spitzen bis 12 Cent verschoben). Die Zahlen zu RT3 a in §1.5, §3.3 und §5 stammen von solchen Modellen. Gebaut ist **RT3 e**:
alle 117 Pole unter 6 kHz, darüber ein Hochpass mit der Ecke beim halben letzten Pol — passiv, Spitzen 1–22 auf 1,1 Cent;
dazu **BS3 a** (der Stimmer prüft jede Stelle über den Weg der App, Proben §5). Neu gestimmt: jede Taste bei jeder Stärke
auf ±10 Cent, der 2. Naturton −3 / 0 / +1 Cent; der Wächter 34m-7e ohne Befund.
