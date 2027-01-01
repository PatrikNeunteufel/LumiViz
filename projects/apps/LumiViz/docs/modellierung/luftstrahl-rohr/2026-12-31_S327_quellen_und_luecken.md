# Klasse 9, Luftstrahl: was belegt ist und was fehlt

> **Sitzung:** S327 (2026-12-31), Opus 5.6; erster Schritt der Stufe 38 (FK5-2 a), Grundlage für den Teilplan.  
> **Gelesen:** die Berichte der Werkbank [ls01](recherche/2026-12-31_S327_quellen_werkbank_ls01.md) (Quellen) und
> [ls11](recherche/2026-12-31_S327_grundlagen_werkbank_ls11.md) (Rechnung), die tragenden Seiten am Bild; Befunde in deren Kopf.  
> **Nichts geändert** an Vorlage und Programmcode. Gerechnet sind Drücke aus Abbildungen, das
> Fenster und die Resonanzen der Querflöte, kein Ton.  
> **Entschieden:** FL1 a, FL2 a (Patrik S327); die fünf freien Quellen sind gelesen. FL3 a: ls21 und ls22 sind gelaufen und
> gegengelesen. FL4-1 a: die Maße der Blockflöte bleiben lokal, bis das Museum antwortet. FL5 a: Altflöte aus der gestreckten Querflöte.

## Ergebnis

- **Shakuhachi:** am besten belegt. Bohrung und alle fünf Tonlöcher sind vermessen. Die Anblaskante fehlt, dafür gibt es eine Korrektur je Griff.
- **Blockflöte:** baubar als Alt. Eine barocke Altflöte ist mit Bohrung, Löchern, Kopf, Druck und Tonhöhe je Griff vermessen (ls21);
  die Maße bleiben lokal, bis das Museum antwortet (FL4-1 a). Für den Sopran gibt es nur Kopf und Munddruck.
- **Querflöte:** baubar. Bohrung, Löcher, Klappen und Mundloch liegen im Repo (Dickens 2007) und treffen die gemessenen Resonanzen auf
  9 Cent Streuung. Blasdruck und Strahllänge sind belegt.
- **Labialpfeife:** Mensur und Mund sind an zwei Orgeln vermessen, die Rechte an den Daten sind aber unklar. Kernspalt und Wind gibt es nur als
  übliche Werte.
- **Altflöte:** kein vermessenes Instrument. Boehms Entwurf stützt die im Verhältnis 4 : 3 gestreckte Querflöte auf 3,8 mm; so wird sie gebaut (FL5 a).

## Stand je Instrument

| Instrument | Bohrung | Tonlöcher | Mund und Strahl | Blasdruck | Messung zum Vergleich |
|---|---|---|---|---|---|
| Blockflöte (Sopran) | nur Durchmesser am Kopf, 13,2 mm (Blanc 2010 Table I) | fehlen | belegt: W 4,45, H 9,48, h 0,67 mm (ebd.) | belegt je Note, C5 bis E7 (ebd. Fig. 8) | keine am Sopran; Volksflöte mit Tonhöhe, Pegel, Spektrum (Rucz 2026) |
| Shakuhachi | belegt, 14 Abschnitte (Yoshikawa & Kajiwara 2015 Table 2) | belegt, 5 Löcher mit Länge (ebd.) | Kante und Lippenabstand fehlen; Endkorrektur 34 bis 48 mm je Griff (ebd. S. 319) | fehlt | gespielte Frequenzen für 7 Griffe in bis zu 4 Registern (ebd. Table 1) |
| Querflöte | belegt mit Kopfstück, Mundloch und Fußende (Dickens 2007, Programmdatei; drei Punkte auch in Wolfe & Smith 2003 Table I) | belegt mit Kamin und Klappen (Dickens); Orte und Durchmesser auch in Table I | Strahllänge je Note, Lippenöffnung 5 bis 12 mm breit (Fletcher 1975 S. 234); Mundloch 11,5 mm | belegt für vier Spieler, pp / mf / ff (ebd. Fig. 1) | Impedanz je Griff (UNSW, ohne Lizenz, nur lokal); Teiltöne laut und leise (Fletcher Fig. 3) |
| Altflöte | fehlt | fehlen | wie Querflöte angenommen | gleiches Gesetz wie Querflöte (Fletcher S. 233) | Aufnahmen Iowa |
| Labialpfeife | Durchmesser je Pfeife, Halbierung je 15,6 bis 16,4 Halbtöne (VAO, Rechte unklar) | keine nötig | Mundbreite 0,236 bis 0,241 des Umfangs, Aufschnitt 0,32 bis 0,33 davon (VAO); Kernspalt 0,4 und < 0,5 mm (Abel 2006, Castellengo 1999) | üblich 490 bis 981 Pa (Edskes 2022) | keine geladen |

W ist der Abstand vom Kernspalt zur Kante, H die Breite des Strahls, h seine Höhe.

## Was das Gegenlesen an den Berichten ändert

### Der Druck steigt nur mit der Frequenz, nicht mit ihrem Quadrat

ls11 legt das Druckfenster je Note mit festem θ = U/(f · W) fest, also P ∝ f². Die Spieler tun das nicht. Abgelesen aus Blanc Fig. 8
([Tabelle](recherche/2026-12-31_S327_blasdruck_blanc_2010.tsv), Ablesefehler rund 3 %):

| Flöte | Note | Munddruck | θ | Fenster von ls11, Option O2 |
|---|---|---|---|---|
| Sopran | C5 | 373 Pa | 10,7 | 474 bis 948 Pa |
| Sopran | F5 | 501 Pa | 9,3 | – |
| Sopran | C6 | 811 Pa | 7,9 | 1594 bis 3189 Pa |
| Sopran | F6 | 1061 Pa | 6,8 | – |
| Alt | F4 | 464 Pa | 14,2 | – |
| Alt | C5 | 665 Pa | 11,4 | – |
| Alt | C6 | 1117 Pa | 7,4 | – |

- Über den ganzen Umfang steigt der Druck am Sopran mit f^0,97, am Alt mit f^0,88. Fletchers Querflötisten liegen im *mf* bei f^0,70 bis
  f^1,22; sein Gesetz p = 0,008 · ν ist linear.
- **Folge:** θ fällt nach oben und verlässt bei den hohen Noten den Bereich 7 bis 17, den Blanc als üblich nennt. Ein Kern mit einem festen θ
  bläst C6 zwei- bis viermal zu stark. Der gemessene Druck je Note wird die Zielgröße; ob das Modell dort im richtigen Register spielt,
  ist der erste Prüfpunkt.
- **Grenze:** ein Spieler, eine Stärke. Wie weit pp und ff an der Blockflöte auseinanderliegen, steht dort nicht.

Probe: [proben/2026-12-31_S327_blasdruck_abgelesen.py](proben/2026-12-31_S327_blasdruck_abgelesen.py).

### An der Querflöte macht nicht immer der Druck die Stärke

Abgelesen aus Fletcher Fig. 1 ([Tabelle](recherche/2026-12-31_S327_blasdruck_fletcher_1975.tsv), Ablesefehler rund 5 %), Druck im ff geteilt
durch den im pp:

| Spieler | C4 | G4 | C5 | G5 | C6 | G6 | C7 |
|---|---|---|---|---|---|---|---|
| A | 2,0 | 2,1 | 2,0 | 1,7 | 1,9 | 1,3 | 1,1 |
| B | 1,6 | 1,3 | 1,3 | 1,1 | 1,0 | 1,2 | 1,1 |
| C | 1,7 | 1,4 | 1,3 | 0,9 | 1,2 | 1,2 | 1,1 |
| D | 1,9 | 3,3 | 3,4 | 2,0 | 2,1 | 1,7 | 1,9 |

Den Rest macht die Lippenöffnung (S. 235). Der Grundton bleibt dabei fast gleich laut, die oberen Teiltöne ändern sich. Der Weg der Stärke
braucht an der Querflöte also zwei Größen: Druck und Breite des Strahls.

### Eine Flöte mit Löchern lag ungelesen in der Werkbank

Rucz & Kégl-Tourneix 2026 (CC BY 3.0, „Preliminary document“) vermessen eine siebenbürgische Hirtenflöte mit Kernspalt und sechs
Löchern auf ±0,05 mm ([Maße](recherche/2026-12-31_S327_volksfloete_rucz_2026.tsv)). Dazu kommen:

- gemessene Tonhöhe je Griff von A4 bis D7; ihre eigene Rechnung mit Kettenmatrizen liegt im Mittel 13, höchstens 47 Cent daneben,
- Pegel je Ton mit 31 dB Spanne und höchstens 1,1 dB Streuung,
- Teiltöne für A4, A5 und A6,
- die Mündungskorrektur des Fensters: 21 mm aus ihrer Rechnung in drei Dimensionen, 34 mm nach Ernoult & Fabre, 12 mm nach Verge (tiefe
  Frequenzen, abgelesen).

Damit lässt sich das Modell aus Kopf, Fenster und Löchern prüfen, bevor die Maße einer Blockflöte da sind. Die drei Werte zum Fenster zeigen
auch, wie unsicher dieser Teil ist. Die Tabelle nennt 368,20 mm Länge, der Text 386,5 mm; das passt zusammen: 368,20 mm zählen ab der
Blockkante, 18,30 mm misst der Fuß (38-2).

### Die fehlenden Maße der Querflöte gibt es

Dickens hat für seine Dissertation (UNSW 2007) dieselbe Flöte modelliert, die Wolfe & Smith vermessen haben, eine Pearl PF-661. Die Eingabe
seines Programms steht öffentlich im Netz (GitHub `buha/flute-thesis`, `xml/ModernFlute.xml`). Sie enthält alle vier Maße, die ls01 vermisst:
Mundlochkamin, Verlauf im Kopfstück, Fußende, Kamin und Klappe je Loch.

- **Gegenprobe:** die 15 Lochorte, aus den Rohrstücken aufsummiert, stimmen mit Table I auf höchstens 0,8 mm überein.
- **Abweichung:** die Löcher Tr1 und Tr2 heißen dort umgekehrt; das bei 201 mm misst 7,4 statt 8,0 mm. Am Mundloch gibt Dickens 8,53 mm
  Radius der Bohrung, Table I 8,75 mm.
- **Bauart:** Dickens' Datei nennt die Flöte „open hole“, Wolfe u. a. 2001 „closed hole“; die Lage der Löcher ist nach Wolfe dieselbe.

### Die Maße der Querflöte bestehen die Gegenprobe

Aus den Maßen von Dickens gerechnet und gegen die an der UNSW gemessene Impedanz derselben Flöte gelegt, 25 °C, zwölf Griffe von C4 bis B4
([Probe](proben/2026-12-31_S327_querfloete_impedanz.py), [Maße](recherche/2026-12-31_S327_querfloete_masse_dickens_2007.tsv)):

| Minimum der Impedanz | Mittel | Streuung (1 σ) | größte Abweichung |
|---|---|---|---|
| erstes | 0 Cent | 9 Cent | +19 (F4) |
| zweites | 0 Cent | 8 Cent | +22 (G♯5) |
| drittes | −4 Cent | 7 Cent | −16 (A4-Griff) |

- **Angepasst ist ein einziger Wert** für alle Griffe: 14,7 mm Rohr am Mundloch. Der Messkopf trägt dort ein Rohrstück, das umgerechnet
  12,8 mm entspricht (6,0 mm Länge, 7,8 mm Durchmesser, Wolfe u. a. 2001). Der Wert passt also auch von außen.
- Die Formeln für Löcher und Verluste sind die der Klasse 8. **Tr1 und Tr2** stehen so, wie Dickens sie angibt; der Widerspruch zu Table I
  spielt bei geschlossenen Trillerklappen kaum eine Rolle.
- **Nicht geprüft:** die Griffe der dritten Oktave, Höhe und Güte der Extrema, der Einfluss der Klappen (die Probe rechnet die Löcher ohne sie).
- **Rechte:** Dickens' Programme tragen keine Lizenz. Übernommen sind nur die Maße, mit Quelle (FL2 a). Die Impedanzdatei bleibt lokal.

### Das Fenster der Blockflöte ist berechenbar

Ernoult & Fabre 2017 geben Table 1 (Maße von fünf Flöten) und Gl. (28) bis (30). Nachgerechnet
([Probe](proben/2026-12-31_S327_fenster_und_bak.py)) treffen die Formeln ihre eigenen Balken in Fig. 10 auf ±8 kg/m⁴; ihre Streuung gegen
444 gerechnete Geometrien ist 5 %, die der Messung rund 20 %. Als Verlängerung der Bohrung sind das 31 mm am Sopran und 41 mm am Alt.

- **Grenze:** gültig für tiefe Frequenzen (k · r < 0,5; am Sopran bis rund 4 kHz). Bastien u. a. finden mit so gerechneten Fenstern bis
  über 20 Cent Fehler und stimmen darum an der Messung nach.
- **W ist nicht gleich W:** hier zählt die Öffnung ohne Fasen (Sopran 3,0 mm), bei Blanc die Strahllänge mit Fasen (4,45 mm).

### Der Blasdruck hängt stark am Instrument

Bak 1976 Fig. 20 gibt den Druck, bei dem eine Altblockflöte rein spielt, künstlich angeblasen
([Tabelle](recherche/2026-12-31_S327_blasdruck_bak_1976.tsv)):

| Note | Bak, rein bei | Blancs Spieler am Alt | Verhältnis |
|---|---|---|---|
| F4 | 55 Pa | 464 Pa | 8,4 |
| C5 | 124 Pa | 665 Pa | 5,4 |
| C6 | 178 Pa | 1117 Pa | 6,3 |
| F6 | 328 Pa | 1601 Pa | 4,9 |

- **Der Anstieg stimmt überein** (Bak f^1,07, Blanc f^0,88), **die Lage nicht**. Baks Spieler blasen im Stück 200 bis 400 Pa um A5 bis D6, also
  über dem reinen Druck, aber weit unter Blanc. Die Ursache ist offen; die Instrumente sind verschieden gebaut.
- **Folge:** ein Druck lässt sich nicht von einer Flöte auf eine andere übertragen. Er muss zu Fenster und Kernspalt der gerechneten Flöte
  gehören.
- **Tonhöhe:** Bastien u. a. blasen eine Yamaha-Altflöte von F4 bis F5 mit festem θ = 11 künstlich an; das erste Register spricht überall an.
- **Weiter offen:** Druck im pp und ff, Bak nennt keine Stärken.

### Kleinere Punkte

- **Vibrato:** Fletcher meint ±10 % des Blasdrucks (S. 237), ls11 rechnet mit ±5 %. Das Modell schwankt weiter zu wenig, aber eher
  5- bis 10-fach statt 10- bis 20-fach (nicht nachgerechnet).
- **Vorzeichen der Druckquelle:** geklärt, die Vorlage rechnet richtig (Kopf von ls11).
- **Kernspalt:** die Vorlage nimmt an der Blockflöte und an allen Pfeifen 1 mm. Gemessen sind 0,67 mm am Sopran, 0,4 und < 0,5 mm an Pfeifen.
- **Rohr der Blockflöte:** die 19 mm der Vorlage gehören zu Auvrays Laborflöte, der Sopran hat 13,2 mm.
- **Drei Angaben der IC-Doku sind überholt** (`ic/` bleibt im Wortlaut): δ_d stammt von Verge u. a. **1994**, nicht 1997. Zenodo 13919050 ist
  von Lasickas & Caridi. Fletcher 1975 ist frei lesbar.

## Was die Aufträge ls21 und ls22 gebracht haben

Bericht [ls22](recherche/2026-12-31_S327_strahl_druck_geraeusch_werkbank_ls22.md) (Strahl, Druck, Geräusch) mit Befunden im Kopf. Bericht ls21
(Bohrungen) und die Maße von CL 417 liegen lokal unter `…\cmake\samples\Klasse 9 - Luftstrahl-Rohr\Musikmuseet_CL417_Altblockfloete\`.

### Blockflöte: ein vollständig vermessenes Instrument

Alt in f′ von Johann Pörschmann, Leipzig, Musikmuseet Kopenhagen CL 417, Zeichnung T. Bergstrøm 1997: Bohrung an 44 Stellen, acht Löcher,
Kernspalt, Fenster, dazu eine Stimmtabelle mit Blasdruck, Griff und Cent für 24 Noten von f′ bis g‴ (a′ = 415 Hz). Loch- und
Stimmtabelle, Bohrung und Fenster sind am Bild gegengelesen und stimmen.

- **Gegenprobe ohne angepassten Wert**, unabhängig von der Werkbank gerechnet ([Probe](proben/2026-12-31_S327_blockfloete_gegenprobe.py)), 20 °C:

  | Griffe | Zahl | Mittel | Streuung (1 σ) | größte |
  |---|---|---|---|---|
  | Daumen zu oder offen (f′ bis g♯″) | 16 | −61 Cent | 15 Cent | −84 |
  | Daumen halb offen (a″ bis g‴) | 11 | −12 Cent | 19 Cent | −34 |

  Die Werkbank kommt mit eigenem Programm auf −59 / 15 und −10 / 19 Cent.
- **Offen:** der Versatz von 61 Cent und der Abstand von 49 Cent zwischen den Registern. Temperatur und Strahl gehen in diese Richtung,
  geklärt ist es nicht. Erst am Modell mit Strahl prüfen, dann stimmen.
- **Der Druck passt zum Instrument:** 118 Pa (f′) bis 530 Pa (g‴). Daraus θ = 10,0 an f′, 9,6 an c″, 5,6 an c‴, 4,8 an g‴. Auch hier fällt θ nach
  oben, wie bei Blancs Sopran, und in der Tiefe liegt es bei den 11 von Bastien.
- **Fehlt:** Durchmesser der Unterschneidung („slightly undercut“), Winkel der Kante, Höhe der Fensterwände, Stufe am Labium. Die Länge von
  Loch 7 ist gerechnet. Die Maßtabelle liegt lokal.
- **Stimmung:** für a′ = 440 Hz muss die Flöte um rund einen Halbton kürzer werden. Das gehört in den Teilplan.

### Altflöte: die gestreckte Querflöte trifft Boehms Entwurf

Ein vermessenes Instrument gibt es weiter nicht. Boehms Lochorte für die Flöte in G (Miller 1922, nach Redcay S. 59, am Bild gelesen) liegen
aber fast genau auf der Pearl PF-661, im Verhältnis 4 : 3 gestreckt ([Probe](proben/2026-12-31_S327_altfloete_streckung.py)):

| Größe | Boehm | gestreckte Querflöte |
|---|---|---|
| zwölf Lochorte G4 bis G♯3 ab Mundloch | 354,0 bis 746,8 mm | höchstens 3,8 mm daneben (G♯3), im Mittel der Beträge 1,6 mm |
| Bohrung | 26 mm | 25,3 mm (Haynes 1930: 25,27 mm, Redcay S. 29, nicht am Bild) |
| Löcher | 19,3 mm | 17,6 bis 20,5 mm |
| Kork ab Mundlochmitte | 20,5 mm | 23,3 mm |

- **Grenze:** Der Bezugspunkt von Boehms Längen ist von der C-Flöte übernommen. Kopfstück, Mundloch und Lochlängen sind bei Boehm nicht
  beziffert; dort bleibt die Streckung eine Annahme. Klappenhub 6 mm gegen gestreckt 2,8 bis 3,7 mm.

### Strahl: der Tiefpass lässt sich durch eine Quelle ersetzen

- **Vorlage:** der Strahl folgt der Schnelle, Verstärkung fest, dazu ein Tiefpass ohne Quelle, dessen Ecke auf dem Grundton liegt.
- **Quellen:** der Strahl folgt der **Auslenkung** a = v/(iω) (Fletcher & Thwaites 1979 Gl. 37, Price u. a. 2015 Gl. 7 bis 10). Der Faktor 1/ω gibt
  dieselbe Steigung wie der Tiefpass, −6 dB je Oktave. Wachstum und Laufzeit hängen an der Frequenz (Gl. 14 bis 16).
- **Scharfe Grenze:** über kb ≈ 1,2 bis 2,5 wächst der Strahl gar nicht mehr. Gemessen sind 2,1 bis 3,1 kHz bei 40 bis 100 Pa. An einer Blockflöte liegt
  sie je nach Breite des Strahls zwischen rund 4 und über 10 kHz; diese Breite ist nicht gemessen.
- **Nicht gezeigt:** ob damit die falschen Moden bei 2,4 bis 4,3 kHz verschwinden. Das ist der erste Versuch am Prüfstand.

### Blasdruck der Blockflöte in drei Stärken

García u. a. 2011 Fig. 5, eine Altflöte, ein Berufsspieler ([Tabelle](recherche/2026-12-31_S327_blasdruck_garcia_2011.tsv)): C5 156 / 260 / 555 Pa,
C6 321 / 529 / 858 Pa in pp / mf / ff. Das Verhältnis ff zu pp liegt zwischen 2,0 und 3,6. Pegel dazu fehlen.

## Was an der Vorlage offen ist, unabhängig von Quellen

- **Der Tiefpass des Strahls hat keine Quelle** (Ersatz siehe oben, noch nicht gerechnet). Ohne ihn spielt die Vorlage auf Moden bei 2,4 bis 4,3 kHz. Die Aufsätze vermeiden das, indem
  sie nur drei bis fünf Moden rechnen. Physikalisch begründet ist keiner der beiden Wege. Es fehlt außerdem die Impedanz des Fensters.
- **Kein Mund, keine Löcher:** jede Note ist ein eigener Zylinder. Die Bausteine für Löcher und Griffe gibt es seit Stufe 37
  (`common/Tube`, `woodwind/Bores`), den Mund als zweites offenes Ende seit 38-2 (`woodwind/Flutes`).
- **Am Ton gemessen (S311):** an der Blockflöte treffen 34 von 75 Tönen, an der Shakuhachi 7 von 75. Die Labialpfeife trägt bis auf einen
  Sprung bei C♯6. Quer- und Altflöte spielen nicht.

## Lücken, nach Gewicht

| Nr. | Lücke | Betrifft | Beste Spur |
|---|---|---|---|
| L1 | Bohrung und Löcher | Altflöte | kein Instrument gefunden; gestreckte Querflöte, an Boehms Lochorten auf 3,8 mm bestätigt (FL5 a) |
| L2 | Bohrungsverlauf und Tonlöcher | Blockflöte | **geschlossen für den Alt** (Pörschmann CL 417; Maße lokal, FL4-1 a). Sopran fehlt |
| L3 | Rechte an den Maßen | Querflöte | **geschlossen** (FL2 a): Maße mit Quelle im Repo, Impedanz nur lokal |
| L4 | Impedanz des Fensters und des Mundlochs | alle | **Fenster geschlossen** (Ernoult & Fabre 2017). **Mundloch geschlossen** (38-2): Seitenloch mit dem Lippenrohr von Wolfe u. a. 2001; die Länge je Taste stellt 38-4 |
| L5 | Ursache oder Quelle für den Tiefpass des Strahls | alle | Ersatz belegt (Fletcher & Thwaites 1979, Price 2015); Wirkung und Strahlbreite am Prüfstand klären |
| L6 | Anblaskante, Lippenabstand, Blasdruck | Shakuhachi | nichts gefunden, auch nicht mit ls22; Ersatz: Endkorrektur je Griff, Druck wie an der Querflöte |
| L7 | Kernspalt und Wind je Pfeife; Rechte der VAO-Daten | Labialpfeife | kein Prinzipal 8′ gefunden (ls22); fünf Holzpfeifen eines Tons mit 700 Pa (Rucz 2023). Töpfer 1855 für die Mensur, gemeinfrei |
| L8 | Druck im pp und ff | Blockflöte | **geschlossen** (García 2011, pp / mf / ff); Pegel dazu fehlen |
| L9 | Pegel des Anblasgeräuschs, Flatterzunge | alle | Gesetz des Geräuschs belegt (Hirschberg & Verge 1995), Pegel nicht; Flatterzunge nur geschätzt. An den Aufnahmen messen, wie am Blech |
| L10 | Bezugsaufnahmen aller fünf | alle | Iowa (Quer- und Altflöte), VCSL (Blockflöten, Orgel, CC0), VSCO 2 CE (Flöte, CC0); Shakuhachi nicht gesucht |

## Was für den Teilplan schon feststeht

- **Zuerst die Volksflöte am Prüfstand.** Nur dort liegen Maße, Griffe, Tonhöhe und Pegel desselben Instruments vor.
- **Griffe aus Tonlöchern** statt eines Zylinders je Note, mit den Bausteinen der Klasse 8. Daran hängen das obere Register der Blockflöte und
  die Gabelgriffe der Shakuhachi.
- **Der Mund als zweites offenes Ende** ist der neue Baustein dieser Klasse.
- **Der gemessene Druck je Note** ist Zielgröße, nicht ein Fenster aus festem θ.
- **y₀ ist nicht null.** Mit y₀ = 0 fehlen alle geraden Teiltöne; Auvray rechnet mit 0,1 mm, Terrien mit 0,2 mm.
