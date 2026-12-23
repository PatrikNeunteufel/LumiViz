# Herleitung des halben Pedals (HP7 a)

> **Auftrag:** HP7 a, HP7-1 a (`docs/audio/Spielweisen_Konzept.md` §4.1), Stufe 31f  
> **Datum:** 2026-12-23 (Session 305, Fable 5.2; Quellensuche ein Agent mit Opus)  
> **Stand:** Herleitung fertig, Entscheide HP7-2 bis HP7-4 vorgelegt, nicht entschieden; kein Programmcode geändert  
> **Proben:** `proben/2026-12-23_S305_halbpedal_probe.cpp` (bauen mit `…_halbpedal_bau.bat <objektordner>`), `…_halbpedal_abklingzeiten.py`, `…_stulov_abb_ablesen.py`  
> **Quellen:** [Bericht des Agenten](recherche/2026-12-23_S305_daempfer_pedalweg_quellen.md); die Arbeiten liegen unter `…\cmake\quellen\hammer-saite\`

## 1. Ergebnis in Kürze

1. **Die kleine Höhe im Prototyp von S302 hat zwei Ursachen im Prototyp und eine in der Quelle.** Der Prototyp legte den Dämpfer
   an das Mittel der drei Saiten; das ist an G3 nach 1 s nur 0,054 mm groß, jede Saite für sich schwingt 0,25 mm. Feder und
   Reibung waren so weich gesetzt, dass der Dämpfer die Saite nicht auf die Höhe begrenzt, sondern nur langsam bremst. Und die
   Höhen bei Stulov u. a. 2012 (0,005 und 0,1 mm) sind Stellgrößen ihrer Simulation, keine Messwerte.
2. **Es gibt eine Messung der Höhe.** Lehtonen, Askenfelt, Välimäki 2009 haben am Steinway C die Höhe des Dämpfers in Schritten
   von 0,08 mm verstellt und gemessen. Der Bereich des halben Pedals ist rund 0,9 mm (Diskant) bis 1,35 mm (Bass) hoch, gezählt
   ab der Stellung „ganz gedämpft“ mit zusammengedrücktem Filz. S302 kannte nur die Zusammenfassung dieser Arbeit.
3. **Die Messung widerspricht der Annahme hinter HP7 a.** Nach der Berührung klingt der Ton nicht frei weiter. Seine Abklingzeit
   wächst stetig mit der Höhe, von 0,4 s (gedämpft) über 1,7 s (Mitte) bis über 10 s (frei). Auch HP7 b (gedämpft bis zur Grenze,
   dann frei) ist damit widerlegt.
4. **Ein Gesetz mit einer Zahl trifft die Messung:** Der Verlust durch den Dämpfer fällt mit (1 − u)^2,5, u die Höhe als Anteil des
   Bereichs. An G3 liegt es an allen Stützstellen innerhalb von 20 % der gemessenen Abklingzeit.
5. **Der Kontakt als Rechnung je Saite (HP7 a im Wortlaut) ist nachgerechnet.** Mit einem über seine Länge verteilten,
   vorgespannten Filz trifft er das Nachklingen an G3 auf Faktor 1,3 und an G2 auf Faktor 1,9, den Abschnitt der Berührung auf
   Faktor 1,9 bis 5,2, und er kostet rund 100 % der Echtzeit je Ton (erlaubt sind 4,6 %).

## 2. Was die Quellen sagen

### 2.1 Lehtonen, Askenfelt, Välimäki 2009 (gemessen)

JASA Express Letters 126(2), EL49–EL54; gelesen im Volltext aus Lehtonens Dissertation (Aalto 2010), Abb. 2 und 3 am Seitenbild.

| Angabe | Wert | Stelle |
|---|---|---|
| Flügel, Töne, Stärke | Steinway C (224 cm); C1, A1, G2, G3, D4, A4; mezzo forte, von Hand gespielt | S. EL50 |
| Stellen der Höhe | an der Mutter der Pedalstange; eine Umdrehung 0,45 mm, ein Schritt (60°) 0,08 ± 0,01 mm, mit Messuhr geprüft | S. EL50–EL51 |
| Bereich von „ganz gedämpft“ bis „ganzes Pedal“ | rund zwei Umdrehungen im Diskant, drei im Bass: 0,9 und 1,35 mm | S. EL50 |
| Drei Abschnitte | frei bis zum Loslassen; Berührung, solange der Dämpfer sich bewegt; danach ein langsameres Abklingen | S. EL51 |
| G3 bei rund 0,5 mm (Mitte des Bereichs) | Berührung 0,16 s lang, der Pegel fällt von −20 auf −31 dB; danach −32 dB bei 1,1 s bis −69 dB bei 2,8 s, also 2,8 s für 60 dB | Abb. 2, abgelesen |
| Nachklingen | „the decay time of the final free vibration increases as the distance between the damper and the string increases“ | S. EL52 |
| Deutung der Autoren | der Dämpfer nimmt vor allem die senkrechte Schwingung, die waagrechte bleibt | S. EL52 |
| Bass | an C1 gewinnt Teilton 8 (am Hammer fast ausgelöscht) Energie; in Mitte und Diskant nicht beobachtet | S. EL53 |
| Teiltöne mit Knoten unter dem Dämpfer | klingen weiter (C1, Teilton 7) | S. EL53–EL54 |

Abklingzeiten für 60 dB aus Abb. 3, am Seitenbild (400 dpi) abgelesen, ± 0,15 s. Schritt 0 ist „ganz gedämpft“.

| Schritt | Höhe mm | G3 Berührung | G3 danach | G2 Berührung | G2 danach |
|---|---|---|---|---|---|
| 0 | 0,00 | 0,32 | 0,38 | 0,75 | 0,69 |
| 2 | 0,16 | 0,38 | 0,47 | 0,60 | 0,57 |
| 4 | 0,32 | 0,56 | 0,88 | 0,84 | 0,54 |
| 6 | 0,48 | 0,68 | 1,71 | 0,90 | 1,14 |
| 8 | 0,64 | 0,85 | 3,18 | 1,17 | 1,75 |
| 10 | 0,80 | 1,12 | 6,47 | 1,42 | 3,46 |
| 12 | 0,96 | 1,97 | 10,65 | 1,81 | 6,02 |
| 15 | 1,20 | — | — | 2,92 | 11,96 |

Vor dem Loslassen: G3 7,7–9,0 s, G2 7,3–8,4 s. Alle 13 und 16 Stützstellen stehen in `…_halbpedal_abklingzeiten.py`.
Für C1, A1, D4, A4 gibt die Arbeit keine Kurven, die Hammergeschwindigkeit nennt sie nicht.

### 2.2 Stulov, Välimäki, Lehtonen 2012 (Simulation)

Die ideale Saite als Wellenleiter, eine Saite, Hammer 3 m/s, Abklingen 8,5 dB/s über einen Reflexionsfaktor. Der Dämpfer kappt
die Auslenkung über der Höhe H. Die Höhen 0,005 mm (ohne Pedal) und 0,1 mm (halbes Pedal) sind gesetzt: „falls down to the
altitude 0.1 mm above the string (part-pedaling)“. Nach dem Kappen klingt ihre Simulation mit der freien Rate weiter.

Die Hüllkurven der Abb. 2 (Aufnahme) und 3 (Simulation), mit `…_stulov_abb_ablesen.py` aus der Vektorgrafik gelesen (Spitze je
5 ms, Pegel gegen 0,8–1,0 s):

| Fenster nach dem Loslassen | +0,05–0,1 s | +0,2–0,3 s | +0,4–0,6 s | +0,9–1,0 s |
|---|---|---|---|---|
| Aufnahme, halbes Pedal | −7,4 | −13,9 | −16,2 | −22,4 (nahe der Strichbreite) |
| Aufnahme, ganzes Pedal | −1,5 | −3,1 | −2,3 | −5,3 |
| Simulation Stulov, H 0,1 mm | −7,9 | −9,4 | −11,5 | −15,2 |
| Simulation Stulov, frei | −1,4 | −2,9 | −3,9 | −9,5 |

Die Aufnahme fällt nach dem ersten Abfall weiter mit rund 12 dB/s, die Aufnahme mit ganzem Pedal mit rund 2 bis 3 dB/s.
Die Simulation zeigt das nur, weil ihre freie Saite selbst mit 8,5 dB/s abklingt. Die Werte von S302 (−10 und −18 dB) waren von
Hand abgelesen; genauer sind −13,9 und höchstens −22,4 dB.

### 2.3 Pedalweg und Filz

| Angabe | Wert | Quelle, Belegkraft |
|---|---|---|
| Leerweg des Pedals | 1–2 mm | Kawai, Regulieranleitung S. 25; Herstellerangabe |
| Ganzer Pedalweg | 20,6 mm (Steinway B), 24,6 mm | PTG-Forum; von einem Techniker gemessen |
| Hub der Dämpfer | 3,2 mm genügen, 4,8 mm reichlich | Mechanical Music Digest; Erfahrungswert |
| Wirksamer Teil des Pedalwegs | 30–50 % | Brauss 2006, zitiert bei Lehtonen 2010 S. 29; Erfahrungswert aus zweiter Hand |
| Halbpunkt in MIDI | 64 | Yamaha US7332670B2; Festlegung |
| Ursache der Zone | das Gewicht des Dämpfers wird schrittweise von der Saite genommen | Yamaha US7332670B2; Beschreibung |
| Ohne Pedal bis zur Ruhe | C2 rund 200 ms, C4 wenigstens 100 ms, C6 rund 40 ms | Askenfelt & Jansson 1988, S. 99 / 105; gemessen |
| Auslenkung C4 | 0,2 / 0,8 / 2 mm bei p / mf / f | Askenfelt & Jansson 1988, S. 87; gemessen |

**Nicht gefunden:** Steife, Verlust und Auflagekraft des Dämpferfilzes am Flügel, die Masse des Dämpferkopfs, der Hub bei
ganzem Pedal als Herstellerangabe, das Hebelverhältnis von Pedal zu Dämpfer. Die Angaben des Agenten außer 2.1 und 2.2 sind
nicht gegengelesen.

## 3. Warum die Höhe im Prototyp so klein war

Die Probe von S305 rechnet in der Basis der Saiten: je Teilton und Saite eine komplexe Amplitude, dieselbe Matrix wie der Kern,
derselbe Hammer, ohne Längskraft. Gegen den Kern geprüft (`probe pruefe`, 18 Fälle über sechs Tasten und drei Stufen):
Kontaktzeit und Kraft gleich, Pegel höchstens 0,23 dB daneben (die Längskraft).

G3, Stufe −8 (Hammer 1,99 m/s), 1 s gehalten, frei:

| Größe unter dem Dämpfer (0,129–0,210 der Länge) | Wert |
|---|---|
| größte Auslenkung in den ersten 50 ms | 0,83 mm |
| größte Auslenkung einer Saite bei 0,95–1,0 s | 0,249 mm (nach oben 0,160 mm) |
| Betrag des Mittels über die drei Saiten bei 0,95–1,0 s | 0,054 mm |
| dasselbe ohne Verstimmung (`S305_CENT=0`) | Saite und Mittel 0,141 mm |

**Ursache 1, mit Gegenprobe:** Die drei Saiten sind 1 s nach dem Anschlag gegeneinander verschoben (Verstimmung und Kopplung
am Steg). Ihr Mittel ist 4,6-mal kleiner als die Auslenkung einer Saite. Der Prototyp von S302 maß am Mittel; so berührte ein
Dämpfer über 0,03 mm nichts mehr. Die Probe stellt das nach (Modell `mittel`): H 0,002 / 0,005 / 0,02 mm geben −10,8 / −8,1 /
−5,4 dB bei +0,2–0,3 s, die Tabelle von S302 nennt −10,3 / −8,9 / −4,4 dB. Je Saite gerechnet (Modell `kontakt`) berührt der
Dämpfer bis 0,1 mm, bei 0,2 mm nicht mehr. Ohne Verstimmung berührt auch das Mittel bis knapp 0,09 mm.

**Ursache 2:** Feder 2·10⁴ N/m und Reibung 3 N·s/m begrenzen die Saite nicht auf H. Je Saite gerechnet geben sie bei
H 0,005 mm −9,4 dB und bei 0,05 mm −3,1 dB (+0,2–0,3 s). Die „passende“ Höhe hing also an zwei frei gesetzten Zahlen.

**Ursache 3:** Die Höhe ist kein Abstand zwischen Filz und ruhender Saite. Gemessen ist sie ab der Stellung, in der der Filz
aufliegt und zusammengedrückt ist; über fast den ganzen Bereich von rund 1 mm berührt der Filz die Saite noch. Stulovs
0,1 mm gehört zu einer Saite, die nach 1 s noch rund 1 mm schwingt (3 m/s, 8,5 dB/s, eine Saite).

## 4. Das Gesetz aus der Messung

Der Verlust durch den Dämpfer ist 1/T_D = 1/T_danach − 1/T_frei. Mit u = Höhe / Bereich und 1/T_D(u) = (1 − u)^n / T_D(0):

| G3, Bereich 1,04 mm (13 Schritte), T_frei 12 s | Schritt 2 | 4 | 6 | 8 | 10 | 12 |
|---|---|---|---|---|---|---|
| gemessen, s | 0,47 | 0,88 | 1,71 | 3,18 | 6,47 | 10,65 |
| Gesetz mit n = 2,5, s | 0,57 | 0,91 | 1,60 | 3,15 | 6,7 | 11,5 |
| n aus dieser Stützstelle allein | — | 2,41 | 2,63 | 2,51 | 2,44 | — |

An G2 (Bereich 1,36 mm) gibt dieselbe Rechnung n = 1,7 bis 2,4; dort ändert sich in den ersten vier Schritten nichts
(0,5–0,7 s). Ein Filz mit der Kennlinie Kraft ∝ Eindrückung^p hat diese Form von selbst: sein Verlust fällt mit der
verbleibenden Eindrückung. Der Exponent passt zu Filz (am Hammer 2,5 bis 4).

Der Abschnitt der Berührung ist schneller als das Nachklingen: an G3 1/T von 3,1 (Schritt 0) über 1,5 (Schritt 6) auf 0,5 1/s
(Schritt 12), ungefähr linear in (1 − u). Er dauert an G3 bei 0,5 mm 0,16 s, solange der Dämpfer nach dem Fallen nachschwingt.
Die Dauer ist nur für diesen einen Fall gemessen.

Die Aufnahme aus Stulov Abb. 2 b passt zu den Schritten 7 bis 8 (0,56–0,64 mm): mit 0,79 s und 2,94 s für 60 dB ergeben sich
−14,0 dB bei +0,25 s (abgelesen −13,9).

## 5. Der Kontakt je Saite, nachgerechnet

Modell `filzv` der Probe: Filz an acht Punkten über seine Länge, je Punkt Kraft = K·(Eindrückung)^p·(1 + β·Tempo), nie unter
null, in Ruhe um den Bereich d0 zusammengedrückt (Auflagekraft 0,1 N je Saite, **Annahme**; p = 2,5, β = 4 s/m). Gemessen wie
in der Arbeit: Ausgleichsgerade durch den Pegel, Berührung 0,02–0,18 s, danach ab 0,2 s.

| Fall | Fehler Berührung (Faktor) | Fehler danach (Faktor) |
|---|---|---|
| G3, Stufe −8 | 2,3 | 1,27 |
| G3, Stufe −20 | 1,9 | 1,29 |
| G3, Stufe 0 | 2,8 | 1,27 |
| G3, p = 3,5 | 3,3 | 1,44 |
| G2, Stufe −8, d0 1,28 mm | 5,2 | 1,87 |
| starrer Klotz statt verteilt (G3, β = 12) | 3,0 | 5,3 |

- Ohne Pedal (Schritt 0) gibt der verteilte Filz an G3 0,41 und 0,45 s gegen gemessen 0,32 und 0,38 s. Der Kontakt geht also
  stetig in den aufliegenden Dämpfer über, anders als der Prototyp von S302.
- Der starre Klotz lässt Teiltöne mit einem Knoten unter dem Dämpfer fast ungedämpft; das trägt nicht.
- Den schnellen Abschnitt der Berührung trifft der Kontakt nicht: dazu fehlt das Nachschwingen des Dämpfers (Masse, Auflage),
  für das es keine Werte gibt.
- Rechenzeit: 2 s Kontakt brauchen 2,1 s (73 Teiltöne, drei Saiten, achtfach feiner, ein Kern), der freie Ton 0,15 s.
- Ein aufliegender Filz drückt die Saite um einen festen Betrag weg. In der Kraft am Steg ist das ein Gleichanteil; er muss aus
  der Messung und aus dem Ton heraus.

Nicht nachgerechnet: der Bass (C1, Energie in Teilton 8) und der Diskant. Für beide gibt es keine Kurven.

## 6. Folgen für Tonname, Rechenzeit und Mitschwingen

**Mit dem Gesetz aus §4** ändert der Dämpfer nur die Abklingrate je Mode über der Zeit. Der Kern rechnet das heute schon mit
einem Wechsel (`polDaempfer` ab `halten`); nötig ist eine Folge von Stücken (Zeit, Rate). Jeder Wechsel kostet ein `exp` je
Mode. Die Rechenzeit des Tons bleibt, wie sie ist.

- Der Ton braucht den Verlauf der Höhe vom Loslassen der Taste bis zu seinem Ende. In den Namen kommt er als Folge von
  Stützstellen (ms ab Anschlag, Stufe von u), wie die Spuren, die heute im Namen stehen (`kurveImTon`). Sechzehn Stufen von u
  sind so fein wie die Schritte der Messung.
- Ein Ton mit Verlauf gilt je Vorkommen (`spieltJeVorkommen`); gleiche Verläufe geben denselben Namen. Ohne halbes Pedal
  (Spur nur 0 und 1) bleiben die Namen, wie sie sind.
- Wartezeit beim ersten Abspielen: mehr verschiedene Töne, jeder so teuer wie heute. Ein Stück, das das Pedal an jeder Note
  anders führt, rechnet jede Note einzeln. Gemessen ist das nicht; es gibt noch kein Stück mit halbem Pedal.
- Mitschwingen: Die mitschwingenden Saiten haben denselben Dämpfer. Ihr Fenster öffnet, sobald u über 0 liegt; jede Saite
  bekommt den Verlust des Dämpfers mal (1 − u)^2,5 dazu, je Stück des Fensters fest. Unter u ≈ 0,5 klingen sie in weniger als
  1,7 s aus und tragen wenig bei.

**Mit dem Kontakt aus §5** stünde derselbe Verlauf im Namen, dazu rund 100 % der Echtzeit für jeden Ton, der unter halbem Pedal
losgelassen wird, und das Mitschwingen müsste jede Saite ebenso rechnen.

## 7. Was offen bleibt

- Bass, Diskant, leise und laut sind nur am Modell geprüft; gemessen sind G2 und G3 bei mezzo forte. Die Dauer der Berührung
  ist ein Wert (G3). Für die übrigen Lagen wird übertragen: der Bereich 1,35 mm im Bass, 0,9 mm im Diskant, dazwischen linear
  über die Tasten (**Annahme**).
- Die Kurve `damper` (0,8 … 0,2 s) ist vorläufig; gemessen sind ohne Pedal 0,38 s an G3 und 0,5–0,7 s an G2. Sie zu setzen
  gehört nach 31i.
- Wie stark der Dämpfer einen Teilton nach seiner Form unter dem Filz trifft, rechnet der Kern nicht (alle gleich). Die Probe
  kann es (Mittel von sin² über die Länge); ebenfalls 31i.
- Thorin 2017 (Mechanik, vielleicht die Masse des Dämpfers) war für den Agenten nicht erreichbar.
