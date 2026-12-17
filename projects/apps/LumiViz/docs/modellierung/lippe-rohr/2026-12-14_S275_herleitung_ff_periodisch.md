# Herleitung K1-1 a: nicht periodisch im ff, zu sauber im Dauerton (Klasse 7)

> **Sitzung:** Seitensitzung zu LumiViz_Session275 (2026-12-14), Fable 5.2  
> **Auftrag:** Entscheid K1-1 a (Patrik S275): die Abhilfe im Modell herleiten statt einer Druckgrenze; dazu Befund 2
> („zu sauber“) mit den Spuren *Atem* und *Lippe* und einer Vorbelegung aus den Noten  
> **Befund davor:** [proben/2026-12-14_S275_k1_ff_periodisch.md](proben/2026-12-14_S275_k1_ff_periodisch.md)  
> **Proben:** `proben/2026-12-14_S275_k1_*` (Bau: `2026-12-14_S275_k1_bau.bat <probe>` gegen die Bibliotheken vom Stand
> S274 in `%TEMP%\lumiviz_s273_alphorn_obj`; Aufruf `<exe> <blech_ic.txt> [threads]`; Ausgaben `.txt` daneben)  
> **Recherche:** drei Agentenberichte unter `recherche/2026-12-14_S275_*_agent.md` (unverändert; je Angabe mit Zitat und
> Belegkraft), von mir an Stichproben gegengelesen (§7)  
> **Stand:** nur Herleitung. Kein Code der Bibliotheken oder Tests geändert; gebaut ist nichts.

## 1. Ergebnis in Kürze

1. **Die Ursache liegt nicht an der Lippe, sondern an der Rechnung des Stoßes im Zylinder** (Schmettern,
   `Wellenschleife::nachher`). Ohne Schmettern ist jede der sieben geprüften Tasten im ff periodisch (−33 … −63 dB neben
   den Teiltönen statt −8 … −26 dB); mit Güte, Kontakt der Lippen oder Lippenfluss wird es nicht periodisch (§2).
2. Es sind **zwei Fehler** (§3):
   - **Faltung (Aliasing).** Im ff bildet sich im Zylinder je Periode eine Stoßfront. Der Kern tastet sie am Takt ab,
     ohne sie in der Bandbreite zu begrenzen. Die gefalteten Obertöne liegen neben den Teiltönen. Sie fallen um 6 dB je
     Verdopplung der Rate; das ist die Handschrift der Faltung eines Sprungs.
   - **Stoßregel.** Überholt eine spätere Welle eine frühere, setzt der Kern den Stoß an den Fuß der Front. Richtig ist
     die Flächenregel: der Stoß läuft mit dem Mittel der Geschwindigkeiten vor und hinter ihm (Hamilton & Blackstock
     Gl. 4.162). An hohen Tasten (Trompete 80, Posaune 72) erzeugt die falsche Regel eine echte zweite Schwingung
     (Nebentöne ±55 … 65 Hz, −10 … −20 dB), die auch bei 192 kHz bleibt. Das sind die „drei Töne“.
3. **Abhilfe, gerechnet (Weg C, §4):** die Entropielösung der Burgers-Gleichung als konkave Hülle (Flächenregel, im
   Mittel ein Schritt je Takt), der Sprung und die Knicke steiler Fronten bandbegrenzt abgetastet. Bei 48 kHz liegen
   danach 0 von 35 Posaunen- und 1 von 29 Trompetentasten (75 ff, −39,6 dB) über −40 dB; ff − pp, Helligkeit, Lautheit
   über den Umfang, pp und Stimmung bleiben, die Rechenzeit steigt um rund 0,1 … 0,5 Prozentpunkte.
4. **Die Lippe mit einem Freiheitsgrad, der fehlende Kontakt, die Lippenwerte und der Blasdruck nach LR14 a sind an
   diesem Befund nicht beteiligt.** Der Stoß selbst ist richtig am Platz: der Stoßabstand des Modells im ff (2,2 … 3,4 m
   an der Posaune) liegt über den gemessenen der lautesten Stufe (0,9 … 1,6 m, Thompson & Strong 2001) — das Modell
   schmettert eher zu wenig als zu viel (§3.4).
5. **Befund 2:** die Tonhöhe hängt im Modell fast nur an der Lippe (0,2 … 1,7 Cent je 0,1 % Lippenfrequenz), der Pegel
   am Blasdruck (0,10 … 0,16 dB je 1 %). Gemessene Schwankungen echter Blechbläser gibt es kaum (eine Obergrenze: 6,9 Cent
   rms an einem Trompetenton); ein Verhältnis Ton zu Atemgeräusch ist nirgends gemessen (§5).
6. **Spuren:** *Atem* ist der Blasdruck, *Lippe* die Abweichung der Lippenfrequenz von der gestimmten in Cent; das
   Lungenvolumen gehört in die Planung, nicht in den Kern. Der Luftverbrauch des Modells weicht von der Messung ab
   (Faktor 0,35 … 6,5) und taugt nicht als Grundlage der Atemplanung (§6).

## 2. Woran es hängt (Probe `k1_ursache`)

Der Zeitschritt des Kerns ist in der Probe aus den öffentlichen Bausteinen nachgestellt (größte Abweichung gegen
`rechneBlechTon`: 0 Pa). Je Taste der ff-Ton an der gestimmten Lippe, 3 s, letzte Sekunde; je Fall genau ein Schalter.
Energie neben den Teiltönen in dB:

| Fall | Tr 60 | Tr 68 | Tr 74 | Tr 80 | Po 41 | Po 62 | Po 72 | Alphorn 61 / 70 |
|---|---|---|---|---|---|---|---|---|
| wie der Kern | −17,7 | −15,7 | −17,6 | −8,4 | −23,6 | −26,2 | −11,7 | −53,8 / −57,4 |
| **ohne Schmettern** | −32,6 | −54,9 | −55,6 | −57,2 | −48,6 | −55,7 | −62,6 | gleich (hat keines) |
| Lippe genau integriert statt Euler | −15,0 | −18,9 | −19,8 | −7,6 | −23,5 | −25,9 | −10,9 | −52,0 / −55,0 |
| Güte 10 statt 20 / 12 | Ton +62 Cent | fast stumm | fast stumm | +158 Cent | −31,4 | −53,4 | −21,7 | −54,2 / −60,5 |
| Kontakt: Steife × 4, Güte 0,5 beim Anliegen (Adachi & Sato) | −28,1, +66 Cent | −15,0 | −24,2 | −17,3, +160 Cent | −33,6, +116 Cent | −27,7 | −23,6 | −34,1 / −38,8 |
| Lippenfluss (verdrängter Fluss, 2 mm) | −17,2 | Ton +33 Cent, leise | −37,1 | −17,0 | −23,7 | −56,8 | −13,2 | −56,6 / −58,8 |

- Nur „ohne Schmettern“ macht alle Tasten periodisch. Es kostet die Helligkeit (Schwerpunkt im ff an der Trompete 60:
  8,6 → 4,2 · f0) und ist deshalb keine Abhilfe, sondern der Hinweis auf den Ort.
- Kontakt, Güte und Lippenfluss verstimmen den Ton um 30 … 320 Cent, nehmen 5 … 15 dB Pegel und machen das Alphorn
  schlechter. Sie sind hier weder Ursache noch Abhilfe. (Die gemessene Güte 1,5 … 2,4 trägt das Modell mit einem
  Freiheitsgrad weiterhin nicht — benannte Lücke seit LR8 a, unberührt.)
- Das Alphorn (modaler Resonator, ohne Schmettern) ist sauber; das passt.

## 3. Die zwei Fehler in der Rechnung des Stoßes

### 3.1 Was der Kern rechnet

`Wellenschleife::nachher` gibt jedem Takt der hinlaufenden Welle eine Ankunftszeit am Ende des Zylinders,
n + L / (c + β_eff · (p⁺ − p⁺₀) / (ρc)) · f_s, und liest dazwischen linear. Kommt ein späterer Takt früher an als der
vorige („überholt“), wird seine Ankunft auf die letzte gesetzt: der Stoß sitzt dort, wo die langsamste Welle vor der
Front ankommt, und springt auf den Wert der überholenden Welle. Gelesen wird am ganzen Takt.

### 3.2 Probe `k1_stoss`: Rate und Stoßregel getrennt

Die Schleife ist in der Probe nachgestellt (`2026-12-14_S275_k1_schleife.hpp`; mit der Regel des Kerns Abweichung
1,3 · 10⁻⁹ Pa von 14,8 Pa) und die Ausbreitung ausgetauscht. Filter bei 96 und 192 kHz mit gleicher Dauer wie bei
48 kHz. Energie neben den Teiltönen in dB bei 48 / 96 / 192 kHz:

| Taste | Regel des Kerns | Flächenregel, am Takt abgetastet | Flächenregel, Sprung bandbegrenzt |
|---|---|---|---|
| Trompete 60 | −17,7 / −53,0 / −53,0 | −16,2 / −20,9 / −27,2 | −49,2 / −52,2 / −53,7 |
| Trompete 68 | −15,8 / −22,1 / −27,7 | −15,1 / −21,4 / −26,4 | −55,3 / −57,1 / −63,0 |
| Trompete 74 | −17,6 / −24,1 / −28,3 | −19,1 / −23,3 / −28,2 | −41,9 / −57,8 / −70,9 |
| **Trompete 80** | **−8,4 / −2,8 / −2,0** (Nebenton +65 / +57 / +55 Hz) | −16,7 / −21,8 / −26,9 | −49,4 / −56,2 / −71,6 |
| Posaune 41 | −23,6 / −29,4 / −35,4 | −22,5 / −28,8 / −34,3 | −48,2 / −48,6 / −48,6 |
| Posaune 62 | −26,2 / −35,1 / −43,3 | −26,0 / −31,8 / −57,1 | −52,3 / −56,5 / −57,1 |
| **Posaune 72** | **−11,7 / −13,0 / −16,3** (Nebenton +37 Hz) | −21,6 / −25,8 / −31,5 | −60,2 / −68,0 / −68,8 |

- **Faltung:** mit der Flächenregel fällt die Energie neben den Teiltönen an jeder Taste um rund 6 dB je Verdopplung
  der Rate, Pegel und Schwerpunkt bleiben. So verhält sich die Faltung eines Sprungs (Spektrum 1 / f). Mit
  bandbegrenztem Sprung liegt sie schon bei 48 kHz bei −42 … −60 dB.
- **Stoßregel:** an Trompete 80 und Posaune 72 bleibt es mit der Regel des Kerns bei jeder Rate bei −2 … −16 dB, mit
  einem festen Nebenton und verschobener Tonhöhe (+9 Cent bei 192 kHz). Das ist eine zweite Schwingung des Modells,
  keine Faltung. Mit der Flächenregel ist sie weg.
- Die ganze Rechnung bei doppelter Rate hilft nicht: Trompete 80 wird schlechter, die anderen gewinnen 6 dB.

### 3.3 Die richtige Lösung: Flächenregel als konkave Hülle

Die verlustfreie Ausbreitung mit amplitudenabhängiger Laufzeit ist die Burgers-Gleichung. Ihre Lösung mit Stößen ist
eindeutig (Entropielösung); der Stoß liegt so, dass er von der mehrdeutigen Welle gleiche Flächen abschneidet (Landau,
Whitham; Hamilton & Blackstock §4.3.4, Gl. 4.155 / 4.156), und läuft mit dem Mittel der Geschwindigkeiten vor und
hinter sich (Gl. 4.162). Geschlossen (Hopf, Lax, Oleinik; Bec & Khanin 2007 Gl. 2.9): mit dem Vorlauf s(y) = L / c −
L / (c + a · w(y)) einer zur Zeit y gestarteten Welle (a = β_eff / ρc, w = p⁺ − p⁺₀) und Φ(y) = ∫ s dy kommt zur
verzögerten Zeit θ die Welle an, deren Start y das Maximum von Φ(y) − (θ − y)² / 2 ist. Das ist eine
Legendre-Transformierte: **die Lösung ist die obere konkave Hülle der Punkte (y, Φ(y) − y² / 2)** (Bec & Khanin §3.1.3).

- Je Takt kommt ein Punkt hinten an die Hülle, Punkte darunter fallen weg (im Mittel ein Schritt je Takt).
- Eine Kante zwischen Nachbarn ist eine Welle: Ankunft = −Steigung, Wert = Mittel der beiden.
- Eine Kante über eine Lücke ist ein Stoß: Zeit = −Steigung, Sprung = Differenz der beiden Enden.
- In der Probe stimmt die Hülle mit der direkten Suche des Maximums überein (Zeilen „Flaeche“ und „Huelle“ in
  `k1_stoss.txt`: an 18 von 21 Stellen auf 0,5 dB gleich, sonst 1,6 … 5,4 dB).

### 3.4 Bandbegrenzt abtasten

Die Lösung ist ein Linienzug mit Sprüngen, mit bekannten Zeiten zwischen den Takten. Statt ihn am Takt abzulesen, kommt
zu den Takten um jeden Sprung Sprung · r(n − t) dazu, r = bandbegrenzte Stufe − Stufe (BLEP: Stilson & Smith 1996,
Brandt 2001), und um jeden Knick einer steilen Front Knick · r₂(n − t), r₂ = bandbegrenzte Rampe − Rampe (BLAMP:
Esqueda, Välimäki & Bilbao 2016). In der Probe: Kaiser-Sinc ±16 Takte, 70 dB, Durchlass bis 0,365 · Rate, linearphasig.
Der Vorgriff von 16 + 8 Takten liegt in der Laufzeit des Zylinders (kleinste Laufzeit minus Vorlauf: 75 Takte an der
Trompete, 182 an der Posaune; kein Beitrag kam zu spät).

- **Nur der Sprung (Weg A)** reicht nicht ganz: 5 Trompetentasten im mf und 3 im ff bleiben über −40 dB. Dort ist die
  Front steiler als ein Takt, hat aber noch keinen Sprung.
- **Sprung und jeder Knick (Weg B)** und **Sprung und Knicke nur an Fronten, deren Stücke kürzer als ein halber Takt
  sind (Weg C)** geben dasselbe Ergebnis; C ist billiger.
- Kein gelesenes Blech-Modell rechnet die Stoßfront bandbegrenzt (Berjamin u. a. 2017: dissipatives TVD-Schema und
  lineares Umtasten; Harrison-Harsley 2018 hört vor dem Stoß auf; Thompson & Strong 2001 melden ein Artefakt beim
  Abschneiden der Harmonischen). Der Schritt ist gegenüber der Blech-Literatur neu; der Beleg ist die Probe.

### 3.5 Ist der Stoß selbst richtig? (Probe `k1_gegen_messung`)

Thompson & Strong 2001 Tab. I rechnen aus dem gemessenen Mundstückdruck einer Tenorposaune (2,72 m) den Stoßabstand
x_s = ρc³ / (β · max dp⁺/dt); in der lautesten Stufe 0,90 m (B♭2), 1,5 m (F3), 1,5 m (B♭3), 1,6 m (D4). Das Modell
(Weg C, β = 1,2 wie dort, aus der Welle am Eingang des Zylinders):

| Taste | pp | mf | ff | gemessen lauteste Stufe |
|---|---|---|---|---|
| B♭2 (46) | 18,5 m | 7,1 m | 3,0 m | 0,90 m |
| F3 (53) | 13,1 m | 6,5 m | 3,4 m | 1,5 m |
| B♭3 (58) | 11,4 m | 5,5 m | 2,8 m | 1,5 m |
| D4 (62) | 9,2 m | 4,4 m | 2,2 m | 1,6 m |

Das ff des Modells liegt beim Stoßabstand zwischen der vierten und fünften von sechs gemessenen Stufen (3,0 / 2,0 m an
B♭2). Der Stoß im Modell ist also kein Auswuchs zu hoher Drücke. Offen und hier nicht gerechnet: die Wandverluste
wirken im Kern erst hinter der nichtlinearen Strecke (in der Reflexion), in Berjamin u. a. über die Länge verteilt.

## 4. Die Wege der Abhilfe gegen alle Zielgrößen (Probe `k1_optionen`)

Alle spielbaren Tasten, pp / mf / ff an der gestimmten Lippe (nicht nachgestimmt), 48 kHz, 3 s, letzte Sekunde.
K = heute; F = Flächenregel, am Takt abgetastet; A = dazu Sprung bandbegrenzt; C = dazu Knicke steiler Fronten;
L = ohne Schmettern; G = Druckgrenze am periodischen Druck (Befund K1 §4, dort gerechnet).

**Trompete (29 Tasten)**

| Zielgröße | K heute | F | A | **C** | L | G |
|---|---|---|---|---|---|---|
| Tasten über −40 dB, pp / mf / ff | 0 / 7 / 26 | 0 / 5 / 26 | 0 / 5 / 3 | **0 / 0 / 1** | 0 / 0 / 1 | 0 im ff; 2 Tasten ohne periodische Stelle |
| Tasten über −30 dB | 0 / 2 / 25 | 0 / 2 / 25 | 0 / 1 / 1 | **0 / 0 / 0** | 0 / 0 / 0 | – |
| außerhalb ±10 Cent (ohne Nachstimmen) | 1 / 1 / 0 | 1 / 1 / 0 | 1 / 1 / 0 | **1 / 1 / 0** | 1 / 2 / 4 | – |
| ff − pp, Median / kleinstes, dB | 10,2 / 8,5 | 10,2 / 8,6 | 10,1 / 8,5 | **10,1 / 8,5** | 9,0 / 8,3 | 5,7 / 3,5 |
| Schwerpunkt pp / mf / ff, · f0 | 2,60 / 3,83 / 5,61 | 2,58 / 3,79 / 5,71 | 2,58 / 3,79 / 5,38 | **2,58 / 3,79 / 5,38** | 2,06 / 2,44 / 2,77 | ff 4,22 |
| Lautheit über den Umfang pp / mf / ff, LU | 14,7 / 14,2 / 13,3 | wie K | 14,7 / 14,2 / 13,2 | **14,7 / 14,2 / 13,2** | 13,5 / 13,3 / 13,8 | nicht gerechnet |
| pp gegen heute (Anblasschwelle) | – | 0,04 dB, 0,06 Cent | 0,04 / 0,06 | **0,04 dB, 0,06 Cent** | 2,0 dB, 8,5 Cent | gleich |
| Rechenzeit, % der Echtzeit (Probe, ein Thread, Taste 68 ff) | 2,84 … 2,93 | 2,87 … 3,33 | 2,91 … 3,01 | **2,99** (B 3,49 … 3,74) | – | wie K |

**Posaune (35 Tasten)**

| Zielgröße | K heute | F | A | **C** | L | G |
|---|---|---|---|---|---|---|
| Tasten über −40 dB, pp / mf / ff | 0 / 2 / 26 | 0 / 2 / 26 | 0 / 0 / 2 | **0 / 0 / 0** | 0 / 0 / 0 | 0 im ff; 2 Tasten ohne periodische Stelle |
| Tasten über −30 dB | 0 / 2 / 23 | 0 / 2 / 23 | 0 / 0 / 0 | **0 / 0 / 0** | 0 / 0 / 0 | – |
| außerhalb ±10 Cent | 0 / 0 / 0 | 0 / 0 / 0 | 0 / 0 / 0 | **0 / 0 / 0** | 0 / 0 / 1 | – |
| ff − pp, Median / kleinstes, dB | 13,5 / 6,9 | 13,5 / 7,3 | 13,5 / 7,2 | **13,5 / 7,2** | 11,2 / 8,5 | 11,9 / 6,6 |
| Schwerpunkt pp / mf / ff, · f0 | 2,01 / 3,11 / 4,65 | 2,01 / 3,11 / 4,66 | 2,01 / 3,11 / 4,59 | **2,01 / 3,11 / 4,59** | 1,79 / 2,23 / 2,55 | ff 4,50 |
| Lautheit über den Umfang pp / mf / ff, LU | 25,8 / 23,2 / 15,5 | 25,8 / 23,2 / 15,7 | 25,8 / 23,1 / 15,6 | **25,8 / 23,1 / 15,6** | 24,8 / 24,6 / 20,9 | nicht gerechnet |
| pp gegen heute | – | 0,02 dB, 0,01 Cent | wie F | **0,02 dB, 0,01 Cent** | 1,3 dB, 7,8 Cent | gleich |
| Rechenzeit, % (Taste 57 ff) | 2,88 … 2,99 | 3,07 … 3,24 | 2,99 … 3,16 | **3,37** (B 4,00 … 4,15) | – | wie K |

- Die Lautheit ist hier am Dauerton je Stärke gemessen (BS.1770 über 2 s), nicht wie der Wächter LP3 a über den Weg der
  App; die Zahl 22 LU (LR21 a) gilt am Wächter. Entscheidend ist: kein Weg außer L ändert sie um mehr als 0,2 LU.
- Nachstimmen (Sekante auf 0 Cent) ändert an A nichts Messbares; die größte Änderung der Lippe 0,7 % an der Posaune. Die
  Stimmung des Stimmers hält also fast; neu gestimmt wird trotzdem (die Abdrücke ändern sich).
- Rechenzeit: aus der Probe mit `std::deque`, neben anderen Läufen gemessen (die Zahlen schwanken zwischen Läufen um
  0,3 Punkte). Am Kern mit der Taktprobe zu messen; der schwerste Fall liegt heute bei 4,69 % (RZ7 a, bekannte
  Abweichung) und läge mit C in der Größenordnung 4,8 … 5,2 %.
- Die ganze Rechnung bei 96 kHz (nicht in der Tafel): Faltung −6 dB, die zweite Schwingung bleibt, Rechenzeit rund
  viermal. Verfehlt −40 dB.

### 4.1 Das Notenende (Probe `k1_ende_sauber`, Teil a)

ff, 1,5 s gehalten, dann setzt der Druck in 50 ms ab. Spitzen zwischen 0,5 und 1,5 · f0:

| | gehalten | Ausklang (0 … 0,1 s nach dem Ende) |
|---|---|---|
| Trompete 80, K | 831 Hz, dazu **896 Hz −20,9 dB und 765 Hz −24,4 dB** | 825, 881 (−16,0), 858 (−17,4), 761 (−17,6) |
| Trompete 80, C | 831 Hz allein (±24 Hz bei −31,5 dB ist das Fenster) | 824, 858 (−20,6), 764 (−26,4), 875 (−27,4) |
| Posaune 72, K | 523 Hz, dazu 559 Hz −24,4 dB, 486 Hz −28,6 dB | 516, 561 (−23,4) |
| Posaune 72, C | 525 Hz allein | 517, 560 (−28,4) |

- Die drei gleichzeitigen Töne (765 / 831 / 896 Hz) stehen mit K im ganzen gehaltenen ff und sind mit C weg.
- Im Ausklang sinkt der Ton um 6 … 8 Hz und fällt in 50 … 100 ms um 17 … 30 dB; daneben liegen bei beiden Wegen Anteile
  20 … 28 dB unter dem Ausklang, also 45 dB und mehr unter dem gehaltenen Ton. Das ist das Ausschwingen von Rohr und
  Lippe (Güte 20) neben dem Ton. Ob es nach der Abhilfe noch hörbar ist, zeigt erst die Hörprobe; hier nicht geklärt.

### 4.2 Was die Abhilfe im Projekt nach sich zieht

- `gemeinsam/Wellenschleife`: die Laufstrecke als Hülle mit bandbegrenzter Ausgabe; `lipReed` **Rechenfassung 3**.
- Neu: `werte/blech_ic.txt` und `blech_stimmung_ic.txt`, Stimmung der drei Instrumente (das Alphorn nur wegen der
  Fassung), `.lvinst`, Pegel, `loop_werte.txt`, Klangfassung, Hörliste `blech_34m`, Demos.
- Der Stimmer prüft die Periodizität weiter nicht; der Wächter der Hauptsitzung (≤ −40 dB) deckt das ab. Mit C ist
  Trompete 75 ff bei −39,6 dB eine Stelle an der Schwelle.
- Nicht berührt: das Alphorn im mf an Taste 66 (−29 dB, Befund K1 §2) — dort gibt es kein Schmettern; eigene Ursache,
  seit S274 bekannt (`proben/2026-12-14_S274_alphorn_taste66*`).

## 5. Befund 2: zu sauber im Dauerton

### 5.1 Was gemessen ist (Bericht `recherche/2026-12-14_S275_schwankung_atemgeraeusch_agent.md`)

| Größe | Wert | Quelle | Belegkraft |
|---|---|---|---|
| Schwankung der Tonhöhe, Trompete Es4 ohne Vibrato | 0,4 % rms gegen die mit 10 Hz geglättete Frequenz (≈ 6,9 Cent), 0,7 % gegen die feste (≈ 12 Cent) | McAdams, Beauchamp & Meneguzzi 1999 Tab. V | gemessen, **ein** Ton; Obergrenze (enthält Einsatz und Analysefehler; „less than 1 %“) |
| Intonation von Ton zu Ton, Trompete | SD rund 15 Cent tief, rund 7 Cent mittel und hoch | Bertsch 1998 | gemessen; Streuung zwischen Tönen, nicht im Ton |
| Schwankung der Amplitude | Glätten über 10 Hz ändert das Spektrum um 2,4 % rms | McAdams u. a. 1999 Tab. IV | gemessen, ein Ton |
| Schwankung des Blasdrucks im Ton | nichts für Blech; Holzbläser: selten ein Plateau, Spitze vor dem Ton 0,35 … 0,60 s | Fuks & Sundberg | Ersatz |
| Atemgeräusch, Pegel gegen den Ton | **nichts gemessen**; „broadband noise measured close to the player's lips“ | Boutin u. a. 2013; Modell: Alecu u. a. 2020 (Rauschen mit der Lippenöffnung moduliert, „low amplitude“ nach Gehör) | qualitativ |
| Einatmen, Dauer | 0,29 … 0,47 s (Sprache) | Werner u. a. 2023; Trouvain u. a. 2020 | Ersatz |

Nicht erreichbar und die erste Wahl für Tonhöhe und Phasenkopplung: Dubnov & Rodet 2003 (HAL, von Hand zu laden).
Aufnahmen von Blechbläsern liegen im Archiv keine (`docs/archiv/Index_samples.md`); die reflexionsarmen Einzeltöne der
TU Berlin (DOI 10.14279/depositonce-19858, von dort stammen Gitarre und Harfe) enthalten auch Trompete und Posaune.

### 5.2 Wie das Modell antwortet (Probe `k1_ende_sauber`, Teil b; Weg C, mf)

| Taste | je 1 % Blasdruck | je 0,1 % Lippenfrequenz (1,73 Cent) |
|---|---|---|
| Trompete 60 / 70 / 80 | −0,05 / 0,00 / 0,00 Cent; 0,10 dB | 0,19 / 1,04 / 1,04 Cent; 0,01 … 0,02 dB |
| Posaune 46 / 58 / 70 | 0,01 / 0,02 / 0,02 Cent; 0,16 / 0,13 / 0,14 dB | 1,66 / 0,98 / 0,60 Cent; −0,02 … −0,08 dB |

Langsame Schwankungen (Ornstein-Uhlenbeck, Ecke 5 Hz), Standardabweichung von Tonhöhe und Pegel im Ton:

| Fall | Trompete 60 / 70 / 80 | Posaune 46 / 58 / 70 |
|---|---|---|
| Blasdruck streut 2 % | 1,4 / 0,6 / 0,3 Cent; 0,2 dB | 1,0 / 0,7 / 0,2 Cent; 0,2 … 0,3 dB |
| Blasdruck streut 5 % | 3,3 / 1,6 / 0,7 Cent; 0,5 … 0,6 dB | 2,5 / 1,7 / 0,5 Cent; 0,5 … 0,6 dB |
| Lippe streut 0,2 % | 0,4 / 2,0 / 2,0 Cent; < 0,1 dB | 2,8 / 1,8 / 1,1 Cent; ≤ 0,2 dB |
| Lippe streut 0,5 % | 1,0 / 5,2 / 5,1 Cent; 0,1 dB | 7,0 / 4,6 / 2,8 Cent; 0,3 … 0,4 dB |
| Turbulenz am Spalt, Fluss · (1 + ε ξ): ε 0,02 / 0,05 / 0,1 | Geräusch −41 / −33 / −27 dB gegen den Ton | −33 … −42 / −25 … −34 / −19 … −28 dB |

- Tonhöhe und Pegel lassen sich im Modell getrennt bewegen: die Lippe trägt die Tonhöhe, der Blasdruck den Pegel. Das
  stützt zwei Spuren.
- Mit der Obergrenze 6,9 Cent wären 0,2 … 0,5 % Schwankung der Lippe verträglich. Mehr als eine Obergrenze an einem Ton
  gibt die Literatur nicht her; ein Wert daraus wäre eine Annahme.
- Für die Stärke des Geräuschs gibt es keinen Messwert. Der physikalische Ort ist klar (Strahl am Lippenspalt, mit der
  Öffnung gepulst, vom Rohr gefärbt); im Kern ist das eine Zeile am Fluss.

## 6. Spuren *Atem* und *Lippe* und ihre Vorbelegung aus den Noten

### 6.1 Was der Kern heute steuert

Die Expression e bestimmt beides zugleich: den Blasdruck P = S · 1,25 · (3,4 / 1,25)^e (LR14 a) und die Lippe (zwischen
den gestimmten Lippen für pp, mf, ff). Der Kern hat genau zwei Stellgrößen des Spielers: P(t) und f_L(t); der Ruhespalt
folgt f_L (LR25 a).

### 6.2 Wie die Spuren sich fügen

- **Atem** a(t), 0 … 1: der Blasdruck nach LR14 a mit a an der Stelle von e. Die gestimmte Lippe folgt weiter a (der
  Stimmer gleicht die Tonhöhe je Stärke über die Lippe aus; ohne das verstimmt eine Änderung des Atems den Ton).
- **Lippe** l(t) in Cent: f_L = f_Note · gestimmte Lippe(a) · 2^(l / 1200). l = 0 ist der Ansatz, den der Stimmer gefunden
  hat. Der Ton folgt l mit dem 0,1- bis 1,0-Fachen (§5.2) — das Ziehen mit den Lippen.
- Ohne Punkte auf den Spuren gilt a = Expression, l = 0: Bit für Bit wie heute. Vibrato und Pitch bleiben; ein Vibrato
  über die Lippe ist dann eine Linie auf der Spur *Lippe*.
- **Lippe als Druck des Mundstücks in Newton ist im Modell nicht darstellbar.** Gemessen ist die Kraft (Kenny 1985 /
  Barbenel u. a. 1988, Trompete: 0,5 … 9 kgf; eine Quarte höher +0,2 kgf tief, +1,4 kgf hoch; 16 dB lauter +0,1 kgf bei
  G3, +1,2 kgf bei C6; Zahlen aus einem OCR-Scan, am Seitenbild gegenzulesen). Wie Kraft auf Lippenfrequenz und Ruhespalt
  wirkt, ist nicht gemessen. Die Kraft kann als abgeleitete Anzeige dienen (Lage und Stärke → Kraft), nicht als
  Stellgröße.
- **Lungenvolumen** ist kein Zustand des Kerns: am Klang ist keine Wirkung des Volumens gemessen (nichts gefunden zu
  Drift von Tonhöhe oder Pegel bei leerer Lunge). Es gehört in die Planung wie der Saitenplan: V sinkt mit dem
  Luftverbrauch der Noten, steigt beim Einatmen; ist V verbraucht, endet der Ton.

### 6.3 Luftverbrauch: das Modell gegen die Messung (Probe `k1_gegen_messung`)

| Trompete | pp | mf | ff |
|---|---|---|---|
| B♭3 gemessen (Fréour, Caussé & Cossette 2010): Fluss ml/s bei Druck kPa | 135 bei 1,27 | 460 bei 2,63 | 626 bei 3,67 (S281: der Text der Quelle sagt 2,67, Fig. 3 / 5 und Tab. 1 geben 3,67) |
| B♭3 Modell (Taste 58) | 107 bei 1,19 | 148 bei 1,97 | 223 bei 3,25 |
| B♭5 gemessen | 28 bei 5,22 | 124 bei 7,75 | 214 bei 9,07 |
| B♭5 Modell (Taste 82) | 182 bei 5,76 | 245 bei 9,49 | 378 bei 15,66 |

Gemessen fällt der Fluss mit der Tonhöhe auf ein Fünftel bis ein Drittel; im Modell steigt er. Das Modell liegt unten
im mf und ff beim 0,3-Fachen, oben beim 1,8- bis 6,5-Fachen. Die Lippe ist an Schwellen angepasst, nicht am Fluss
(Breite 12 mm fest, Ruhespalt als Gesetz). **Benannte Lücke; für die Atemplanung taugt der Fluss des Modells nicht.**
Für Posaune, Horn und Alphorn gibt es keine Flusswerte je Ton (Bericht `…_atem_lippe_autoset_agent.md`); belegt sind
Höchstwerte (Tuba 1,68 l/s; bis S281 hier 2,67 — das ist der Dudelsack, Zeile im Textabzug verschoben) und aus dem Lehrwerk 7 … 120 l/min an der Tuba (Jacobs).

### 6.4 Was eine Vorbelegung aus den Noten bräuchte

Belegt sind wenige Regeln; was nur aus Lehrwerken stammt oder Annahme ist, steht dabei.

| Schritt | Regel | Beleg |
|---|---|---|
| Phrasen | Noten bis zur nächsten Pause, die zum Atmen reicht | Annahme; Lehrwerk: geatmet wird nach dem Phrasenende |
| kürzeste Atempause | rund 0,3 … 0,45 s | Ersatz Sprache (Trouvain 2020, Werner 2023); für Bläser nichts gemessen |
| Luft je Note | Fluss(Instrument, Tonhöhe, Stärke) · Dauer, Fluss aus Messwerten (Trompete: Fréour 2010; andere: offen) | gemessen nur Trompete, zwei Töne |
| Vorrat | bis rund 4 l nutzbar; Flöte 72 … 83 % der Vitalkapazität | Wolfe u. a. 2015 nach Bouhuys (Holzbläser); Cossette 2000 |
| Menge je Einatmen | nach der Länge der kommenden Phrase; volle Atmung an großen Einschnitten, kurze an kleinen | Lehrwerk; gleiches Anfangsvolumen bei wiederholten Phrasen (Cugell 1986) |
| Phrase länger als der Vorrat | an der längsten Pause oder nach der längsten Note teilen | unbelegt |
| *Atem* je Note | aus der Anschlagstufe der Note (wie heute die Expression) | – |
| Verlauf im Ton | kein Plateau; Schwankung nach AT1 | Fuks & Sundberg (Holzbläser) |
| *Lippe* | 0 Cent; je Note ein fester Versatz mit SD nach Lage (15 Cent tief, 7 Cent mittel und hoch), dazu die Schwankung im Ton | Bertsch 1998; McAdams 1999 (Obergrenze) |
| Einatemgeräusch | 0,3 … 0,45 s, 16 … 29 dB unter dem Pegel | Ersatz Sprache |

Nichts gefunden: Vitalkapazität und genutzter Anteil am Blech, Einatemfluss, eine Auszählung, wo Bläser atmen,
Vorhersage von Atemzeichen aus Noten, Ermüdung in Zahlen. Die Vorbelegung schreibt gewöhnliche Punkte auf die Spuren;
sie sind danach von Hand änderbar. Eine Oberfläche dazu braucht vorher eine gebilligte Skizze.

## 7. Quellen und was gegengelesen ist

- **Am PDF gegengelesen (diese Sitzung):** Hamilton & Blackstock 2024 S. 104 (gedruckt), „the speed is the mean of the
  finite-amplitude speeds just ahead of the shock … and just behind it“; Thompson & Strong 2001 S. 560, „The shock
  formation distances … were computed from the outgoing mouthpiece pressures. … the length of the trombone is 2.72 m“.
- **Nur aus den Agentenberichten, nicht am Seitenbild gegengelesen:** alle übrigen Zahlen der §5.1, §6.2 bis §6.4 und
  die Tafel der Stoßabstände. Die Berichte nennen je Zeile Zitat und Belegkraft; Formeln und OCR-Zahlen (Kenny 1985,
  Cugell 1986) sind vor Gebrauch am Seitenbild zu prüfen.
- **Nicht erreicht:** Hirschberg u. a. 1996, Gilbert u. a. 2008, Myers u. a. 2012, Msallam u. a. 2000, Vergez & Rodet
  2000, Dubnov & Rodet 2003, Bouhuys 1964 / 1965 / 1968, Bianco u. a. 2012, Petiot 2003. Adressen für HAL in den
  Berichten.
- **Neu unter `…\cmake\quellen\lippe-rohr\`:** 21 PDFs (Listen mit Adresse und Prüfsumme am Ende der drei Berichte);
  `SHA256SUMS` dort ist nicht nachgeführt, archiviert ist nichts.
- Zur Quasiperiodizität im Modell mit einem Freiheitsgrad: Velut u. a. 2017 finden sie knapp über der Schwelle am
  linearen Rohr, abhängig von der Lippenfrequenz; am Instrument als „son roulant“ bei schlecht getroffener Lippe. Für
  das ff am echten Instrument fand sich keine Quelle. Das deckt sich mit §2: im ff hält die Lippe.

## 8. Grenzen dieser Herleitung

- Gerechnet an gehaltenen Tönen ohne Zug in Bewegung, Dämpfer, Growl, Vibrato; die Probe mischt die Sätze einmal.
- Die Rechenzeit ist an der Probe gemessen, nicht am Kern und nicht mit der Taktprobe.
- Lautheit nicht über den Weg der App (Wächter LP3 a).
- Befund 2 und §6 nur an Trompete und Posaune gerechnet; das Alphorn hat denselben Aufbau an der Lippe.
- Die Hörprobe steht aus: ob „synthetisch“ mit der Abhilfe verschwindet, ist nicht gezeigt, nur dass die Nebentöne es tun.

## 9. Entscheidungsvorlagen

### SS1 — Abhilfe für das ff

- **Ort:** `gemeinsam/Wellenschleife` (`nachher`, `bereite`), Kern `lipReed`; Konzept §6 (34m), LR12 a / LR13 a.
- **Heute:** „eine überholende Ankunft wird auf die letzte gesetzt: Stoß, die Werte verschmelzen“; gelesen am Takt.
- **Problem:** Im ff klingen 26 von 29 Trompeten- und 26 von 35 Posaunentasten mit Nebentönen über −40 dB. Ursache sind
  die Faltung der Stoßfront und eine Stoßregel, die der Flächenregel widerspricht (§3).
- **a (Empfehlung):** Die Laufstrecke rechnet die Flächenregel als konkave Hülle und gibt Sprung und Knicke steiler
  Fronten bandbegrenzt aus (Weg C). `lipReed` wird Rechenfassung 3; Abdrücke, Stimmung, Instrumente, Loop-Werte und
  Hörliste neu. Die Rechenzeit wird am Kern mit der Taktprobe gemessen.
- **b:** Wie a, aber jeder Knick bandbegrenzt (Weg B).
- **c:** Die ganze Schleife rechnet mit doppelter Rate.
- **d:** Druckgrenze am periodischen Druck (K1-1 b, schon abgelehnt) oder Schmettern aus.

*Warum die Empfehlung:* a behebt beide Fehler an ihrer Stelle und hält jede Zielgröße: 0 und 1 Taste über −40 dB, ff − pp
10,1 und 13,5 dB wie heute, Schwerpunkt im ff 5,38 statt 5,61 · f0 (der Unterschied ist die gefaltete Energie), pp auf
0,04 dB gleich, Lautheit über den Umfang auf 0,1 LU gleich. Die Regel ist die der Lehrbücher (Hamilton & Blackstock
Gl. 4.162) und stimmt mit der direkten Lösung überein. b ist gleich gut und kostet 0,5 … 1,2 Punkte Rechenzeit statt
0,1 … 0,5; es wäre die Wahl, wenn die Schwelle „halber Takt“ in C an anderen Tasten oder Raten Reste ließe. c verfehlt
das Ziel (Trompete 80 bleibt bei −3 dB) und kostet das Vierfache. d nimmt der Trompete 4,5 dB Dynamik oder die halbe
Helligkeit. Kipppunkte: liegt die Rechenzeit am Kern im schwersten Fall deutlich über der bekannten Abweichung 4,69 %,
wird die Hülle zuerst ohne `deque` gebaut und neu gemessen; bleibt Trompete 75 ff am Wächter über −40 dB, ist b zu
nehmen; zeigt die Hörprobe das ff danach weiter als „synthetisch“, liegt es nicht an den Nebentönen und die verteilten
Wandverluste (§3.5) und der Ausklang (§4.1) sind als Nächstes zu prüfen.

### AT1 — Natürliche Schwankung im Dauerton

- **Ort:** Kern `lipReed` (Blasdruck und Lippe je Frame), später alle Kerne mit dauernder Anregung.
- **Heute:** Tonhöhe streut 0,00 Cent, Pegel unter 0,06 dB.
- **Problem:** Gemessen ist für Blech nur eine Obergrenze an einem Ton (6,9 Cent rms); Spektrum, Lage und Stärke fehlen.
- **a (Empfehlung):** Zuerst messen: reflexionsarme Einzeltöne von Trompete und Posaune (TU Berlin, dazu Dubnov &
  Rodet 2003 von Hand) mit der eigenen Messkette auf Streuung von Tonhöhe und Pegel und deren Spektrum; danach zwei
  langsame Zufallsprozesse im Kern, einer am Blasdruck, einer an der Lippe, mit Werten aus der Messung.
- **b:** Sofort bauen mit vorläufigen Werten (Lippe 0,2 %, Blasdruck 2 %, Ecke 5 Hz; Belegkraft Annahme), später
  nachmessen.
- **c:** Schwankung erst am Ausgang aufprägen (Tonhöhe und Pegel des fertigen Tons).

*Warum die Empfehlung:* Der Ort ist klar — die zwei Stellgrößen des Spielers —, und das Modell antwortet getrennt
(Lippe → Tonhöhe, Blasdruck → Pegel). Offen ist nur die Größe, und für sie gibt es keine belastbare Zahl: mit 0,2 %
Lippe entstehen je nach Taste 0,4 … 2,8 Cent, mit 0,5 % bis 7 Cent. Ein angenommener Wert wäre später von einem Hörfehler
nicht zu unterscheiden; die Aufnahmen sind frei zu haben und die Messkette steht. Für b spricht, dass Patrik den
Unterschied sofort hören könnte; es wiegt weniger, weil die Abhilfe SS1 ohnehin zuerst gehört werden muss. c verliert
die Kopplung an Stoß und Klangfarbe und gilt nicht für andere Instrumente. Kipppunkt: tragen die TU-Aufnahmen keine
Blechbläser oder sind die Töne zu kurz, dann b mit Kennzeichnung als Annahme.

### AT2 — Atemgeräusch

- **Ort:** Kern `lipReed`, Fluss am Lippenspalt; Wert je Instrument.
- **Heute:** kein Geräusch.
- **Problem:** Kein Messwert für den Pegel des Geräuschs gegen den Ton an einem Blechblasinstrument.
- **a (Empfehlung):** Mit AT1 a zusammen messen (Rest nach Abzug der Teiltöne an denselben Aufnahmen, je Lage und
  Stärke); danach Turbulenz am Spalt im Kern: der Fluss mal (1 + ε · Rauschen), ε als gestimmter Wert je Instrument.
- **b:** Sofort bauen, ε nach Gehör (Alecu u. a. 2020: „low amplitude“), als Annahme geführt.
- **c:** Gefiltertes Rauschen am Ausgang zumischen.

*Warum die Empfehlung:* Am Spalt entsteht das Geräusch von selbst gepulst und vom Rohr gefärbt; ε 0,02 … 0,1 gibt −41 …
−27 dB gegen den Ton, also die ganze Spanne von unhörbar bis rau, und nichts sagt, wo ein echtes Instrument liegt. Der
Rest nach Abzug der Teiltöne ist an Aufnahmen direkt messbar (Baustein B4). b ist schnell, setzt aber einen Wert, den
später niemand mehr prüft. c färbt nicht mit dem Rohr und pulst nicht mit der Lippe. Kipppunkt wie AT1.

### AT3 — Bedeutung der Spuren *Atem* und *Lippe*

- **Ort:** Kern `lipReed` (`BlechAnschlag`), Planung des Loops; später alle Blasinstrumente. Oberfläche erst nach Skizze.
- **Heute:** eine Spur Expression wählt Blasdruck und Lippe gemeinsam.
- **Problem:** Zwei Stellgrößen des Spielers hängen an einer Spur; Lippendruck in Newton und Lungenvolumen haben im Kern
  keine Entsprechung.
- **a (Empfehlung):** *Atem* 0 … 1 ist der Blasdruck nach LR14 a; die gestimmte Lippe folgt ihm. *Lippe* ist die
  Abweichung der Lippenfrequenz von der gestimmten in Cent. Ohne Punkte gilt Atem = Expression, Lippe = 0 (Bit für Bit
  wie heute). Das Lungenvolumen führt die Planung (Verbrauch je Note, Einatmen in Pausen) und zeigt es an; die Kraft des
  Mundstücks ist eine abgeleitete Anzeige.
- **b:** *Lippe* als absolute Lippenfrequenz (ersetzt die gestimmte Lippe), *Atem* als Druck in kPa.
- **c:** *Atem* als Lungenvolumen, aus dem der Kern den Druck ableitet.

*Warum die Empfehlung:* a nimmt genau die zwei Größen, die der Kern hat, und lässt den Stimmer gelten: jede Linie auf
*Atem* bleibt in der Stimmung, jede Linie auf *Lippe* ist ein gewolltes Ziehen. b gibt mehr Freiheit, macht aber jede
Spur ohne genaue Werte verstimmt (die gestimmte Lippe liegt je Taste und Stärke anders, bis 14 % unter dem Ton). c
braucht ein Gesetz Volumen → Druck, das nicht gemessen ist. Kipppunkt: soll die Spur *Lippe* auch den Ruhespalt
unabhängig von der Frequenz stellen (offener oder gepresster Ansatz bei gleicher Tonhöhe), braucht es eine dritte Größe
und zuerst eine Messung ihrer Wirkung.

### AT4 — Luftverbrauch und Vorbelegung aus den Noten

- **Ort:** Planung des Loops (neu), Werte je Instrument.
- **Heute:** nichts.
- **Problem:** Der Fluss des Modells weicht von der Messung um das 0,3- bis 6,5-Fache ab und läuft über die Tonhöhe
  verkehrt; gemessene Flüsse gibt es nur für die Trompete an zwei Tönen, Regeln der Atemplanung nur aus Lehrwerken.
- **a (Empfehlung):** Erst eine eigene Recherche zu Fluss je Ton und Stärke (Bouhuys 1964 / 1965 / 1968 und Fréour
  2010 im Volltext, Posaune, Horn, Tuba) und zu Atemstellen; danach die Vorbelegung mit einem gemessenen Flussgesetz je
  Instrument, den Regeln aus §6.4 mit ihrer Belegkraft, und einer Skizze der Oberfläche zur Billigung.
- **b:** Vorbelegung jetzt mit dem Fluss des Modells und den Regeln aus §6.4.
- **c:** Die Lippe des Modells so ändern, dass auch der Fluss die Messung trifft, dann b.

*Warum die Empfehlung:* Die Vorbelegung steht und fällt mit dem Verbrauch je Note; mit dem Fluss des Modells wäre eine
hohe Phrase nach einem Drittel der wahren Zeit „leer“ und eine tiefe dreimal zu lang. Die Quellen dafür sind benannt
und nur nicht erreicht. c ist der gründlichste Weg, greift aber in LR8 a, LR15 a, LR22 a und die Schwellen ein und ist
eine eigene Herleitung; es lohnt, wenn der Fluss auch am Klang gebraucht wird (Geräusch nach AT2 hängt am Fluss).
Kipppunkt: zeigt AT2, dass das Geräusch mit dem falschen Fluss über den Umfang verkehrt läuft, rückt c vor.

## 10. Entscheide (Patrik S275, 2026-12-14)

- **SS1 a:** Die Laufstrecke rechnet die Flächenregel als konkave Hülle und gibt Sprung und Knicke steiler Fronten
  bandbegrenzt aus (Weg C); `lipReed` wird Rechenfassung 3; die Rechenzeit wird am Kern mit der Taktprobe gemessen.
- **AT1 a:** Schwankung von Tonhöhe und Pegel zuerst an Aufnahmen messen, dann zwei langsame Zufallsprozesse im Kern
  (Blasdruck, Lippe) mit Werten aus der Messung.
- **AT2 a:** Atemgeräusch zusammen mit AT1 a messen, dann Turbulenz am Lippenspalt im Kern mit einem Wert je Instrument.
- **AT3 a:** *Atem* ist der Blasdruck nach LR14 a (die gestimmte Lippe folgt ihm), *Lippe* die Abweichung der
  Lippenfrequenz in Cent; ohne Punkte Bit für Bit wie heute; das Lungenvolumen führt die Planung, die Kraft des
  Mundstücks ist eine abgeleitete Anzeige. Oberfläche erst nach gebilligter Skizze.
- **AT4 a:** Erst eine eigene Recherche zu Fluss je Ton und Stärke und zu Atemstellen, dann die Vorbelegung mit einem
  gemessenen Flussgesetz je Instrument und einer Skizze zur Billigung.

Gebaut ist davon nichts; die Kipppunkte stehen in §9.
