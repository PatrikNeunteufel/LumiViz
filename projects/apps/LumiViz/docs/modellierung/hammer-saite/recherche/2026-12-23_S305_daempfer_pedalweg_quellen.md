# Quellen zum Dämpfer und zum Pedalweg (HP7 a) — Bericht eines Agenten

> **Auftrag:** S305, Herleitung des halben Pedals (HP7 a): Lehtonen u. a. 2009 im Volltext, Pedalweg und Dämpferhub, Filz des Dämpfers, Auslenkung der Saite  
> **Datum:** 2026-12-23 (Session 305, Agent, Opus; nur Websuche, WebFetch und `curl`)  
> **Stand:** unverändert übernommen; gegengelesen in S305 sind Lehtonen u. a. 2009 (Text und Abb. 2, 3 am Seitenbild) und Stulov u. a. 2012 — die übrigen Angaben sind nicht gegengelesen  
> **Geladene Arbeiten:** `…\cmake\quellen\hammer-saite\` (Stulov 2012, Lehtonen 2009, 2007, Dissertation 2010, Askenfelt & Jansson 1988, Chaigne & Askenfelt 1992); die übrigen Dateien des Agenten sind nicht abgelegt  
> **Auswertung:** [Herleitung](../2026-12-23_S305_herleitung_halbes_pedal.md)

---

# Quellen zum Dämpfer des Flügels für ein Modell des halben Pedals

Stand 2026-12-23. Zitate sind bewusst kurz gehalten, der Rest ist umschrieben. „Abgelesen“ heißt: aus einer Abbildung
entnommen, die Zahl steht so nicht im Text der Quelle. „Gerechnet“ heißt: von mir aus Angaben der Quelle umgerechnet.

Kurzformen:

- **L09** Lehtonen, Askenfelt, Välimäki 2009, „Analysis of the part-pedaling effect in the piano“, JASA 126(2), EL49–EL54
- **L10** Lehtonen 2010, Dissertation (Aalto, Handle 123456789/4878)
- **L07** Lehtonen u. a. 2007, JASA 122(3), Klangwirkung des Haltepedals
- **AJ88** Askenfelt & Jansson 1988, „From touch to string vibrations“, STL-QPSR 29(1), 31–109
- **CA92** Chaigne & Askenfelt 1992, STL-QPSR 33(4), 51–72
- **CA94** Chaigne & Askenfelt 1994, Teil I, JASA 95(2)
- **J21** Jiolat u. a. 2021, Clavichord, JASA 150(4)
- **Kawai** Kawai/Shigeru Kawai, Grand Piano Regulation Manual (EN)

## 1. Teilpedal: Aufbau und Abklingen (L09)

| Angabe | Wert | Quelle | Zitat | Belegkraft |
|---|---|---|---|---|
| Flügel | Steinway & Sons Modell C, 224 cm | L09 S. EL50 | – | Versuchsaufbau |
| Töne, Stärke | C1, A1, G2, G3, D4, A4; mezzo-forte, von Hand; Hammergeschwindigkeit nicht angegeben | L09 S. EL50 | – | Versuchsaufbau |
| Messung | Mikrofon rund 30 cm über den Saiten, Beschleunigungsaufnehmer 0,7 g auf dem Dämpfer | L09 S. EL50 | – | Versuchsaufbau |
| Einstellung der Teilstellung | an der Mutter der Pedalstange, nicht am Pedalweg; eine Umdrehung = 0,45 mm Dämpferhöhe | L09 S. EL50–51 | „one full turn corresponded to a 0.45 mm change“ | gemessen |
| Stufe | 60° = 0,08 ± 0,01 mm (Messuhr mit elektrischem Kontakt) | L09 S. EL51; L10 S. 56–57 | – | gemessen |
| Ganzer Bereich „kein Pedal“ bis „volles Pedal“ (Wirkung) | rund 2 Umdrehungen im Diskant, 3 im Bass; **gerechnet 0,9 mm und 1,35 mm** | L09 S. EL50 | „about two and three full turns in the treble and bass range“ | gemessen, mm gerechnet |
| Nullpunkt der Höhe | volle Dämpfung, also Filz eingedrückt; nicht das Lösen von der Saite | L09 S. EL51–52 | – | Definition der Autoren |
| Beispiel G3 bei rund 0,5 mm: Dauer der Berührungsphase | ≈ 0,16 s (0,90 bis 1,06 s; Taste los ≈ 0,84 s), Pegel ≈ −20 auf −31 dB | L09 Abb. 2 | – | gemessen, abgelesen |
| Anfangspegel des freien Nachklingens | steigt von „kein“ zu „voll“ um 5 bis 10 dB (G2 bzw. G3) | L09 S. EL52 | – | gemessen |
| Schwingungsrichtung | der Dämpfer nimmt vor allem die senkrechte Bewegung weg, danach schwingt die Saite vor allem waagerecht | L09 S. EL52 | – | Deutung der Autoren |
| Enge der Zone | Wirkung nur in sehr engem Höhenbereich | L09 S. EL52 | „occurs within a very limited range of damper height“ | gemessen |
| Fast volles Pedal | die drei Phasen sind nicht mehr zu trennen | L09 S. EL52 | – | gemessen |
| Bass, C1 | Dämpfer 192–290 mm ab Agraffe (98 mm lang), Saite 1573 mm, Anschlag 192 mm; der bei vollem Pedal fehlende Teilton 8 erhält Energie (nichtlineare Begrenzung), Teilton 7 (Knoten bei 225 mm, unter dem Dämpfer) klingt langsamer ab | L09 S. EL53–54 | – | gemessen |
| Mitte und Diskant | keine solche Energieübertragung beobachtet; an D4 und A4 bleibt der Grundton nach der Berührung stark | L09 S. EL53–54 | – | gemessen |
| Dämpferform | C1 einchörig, A1 zweichörig (Profil), G2/G3 Doppelkeil, D4 Doppelkeil und Flachfilz, A4 Flachfilz | L09 S. EL50 | – | Beschreibung |

### Nachhallzeiten je Dämpferhöhe (L09 Abb. 3, aus der Vektorgrafik abgelesen, Mittel über drei Aufnahmen)

T60 in s; dB/s = 60 / T60 (gerechnet). Die Höhe setzt voraus, dass die Punkte im Abstand von 0,08 mm liegen und der erste
die volle Dämpfung ist.

**G3 (196,4 Hz)**

| Höhe mm | frei vorher | Berührung | nachher | Berührung dB/s | nachher dB/s |
|---|---|---|---|---|---|
| 0 | 8,02 | 0,41 | 0,37 | 145 | 162 |
| 0,08 | 7,80 | 0,41 | 0,41 | 145 | 145 |
| 0,16 | 7,94 | 0,43 | 0,52 | 140 | 115 |
| 0,24 | 8,05 | 0,51 | 0,65 | 119 | 92 |
| 0,32 | 7,85 | 0,60 | 0,90 | 100 | 67 |
| 0,40 | 8,77 | 0,59 | 1,08 | 101 | 56 |
| 0,48 | 8,55 | 0,68 | 1,70 | 88 | 35 |
| 0,56 | 9,02 | 0,81 | 2,94 | 74 | 20 |
| 0,64 | 8,74 | 0,86 | 3,20 | 70 | 19 |
| 0,72 | 7,72 | 1,46 | 5,76 | 41 | 10 |
| 0,80 | 7,96 | 1,15 | 6,48 | 52 | 9 |
| 0,88 | 8,00 | 1,52 | 8,75 | 40 | 7 |
| 0,96 | 7,95 | 1,99 | 10,63 | 30 | 6 |

**G2 (98,12 Hz)**

| Höhe mm | frei vorher | Berührung | nachher | Berührung dB/s | nachher dB/s |
|---|---|---|---|---|---|
| 0 | 8,13 | 0,76 | 0,71 | 79 | 85 |
| 0,08 | 8,02 | 0,73 | 0,63 | 82 | 95 |
| 0,16 | 7,39 | 0,61 | 0,61 | 98 | 98 |
| 0,24 | 7,30 | 0,80 | 0,52 | 75 | 116 |
| 0,32 | 7,51 | 0,83 | 0,56 | 73 | 107 |
| 0,40 | 7,73 | 0,89 | 1,03 | 68 | 58 |
| 0,48 | 7,72 | 0,88 | 1,17 | 68 | 51 |
| 0,56 | 7,86 | 0,98 | 1,12 | 61 | 54 |
| 0,64 | 7,48 | 1,17 | 1,72 | 51 | 35 |
| 0,72 | 8,22 | 1,27 | 2,40 | 47 | 25 |
| 0,80 | 7,90 | 1,42 | 3,46 | 42 | 17 |
| 0,88 | 7,70 | 1,63 | 4,39 | 37 | 14 |
| 0,96 | 8,24 | 1,80 | 6,03 | 33 | 10 |
| 1,04 | 8,38 | 2,27 | 7,77 | 26 | 8 |
| 1,12 | 8,05 | 2,69 | 9,94 | 22 | 6 |
| 1,20 | 8,02 | 2,94 | 11,96 | 20 | 5 |

### Volle Dämpfung und Töne ohne Dämpfer

| Angabe | Wert | Quelle | Zitat | Belegkraft |
|---|---|---|---|---|
| Zeit bis zur Ruhe, C2 | rund 200 ms | AJ88 S. 99, 105 | „approximately 200 ms before the string vibrations have settled“ | gemessen |
| dito C4 | wenigstens 100 ms | AJ88 S. 105 | „considerable, at least 100 ms“ | gemessen |
| dito C6 | rund 40 ms | AJ88 S. 105 | „the damping time is about 40 ms only“ | gemessen |
| Dämpfer fällt auf (Staccato, forte) | rund 80 ms nach Hammerkontakt, prellt danach | AJ88 Text zu Abb. 4 | – | gemessen |
| Warum nicht sofort still | begrenzte Masse; Basssaiten schütteln den Dämpfer | AJ88 S. 99 | „The strings shake the dampers vividly“ | gemessen (Deutung) |
| Oberste Saiten | ohne Dämpfer; keine Taste genannt | AJ88 S. 105 | – | Aussage der Autoren |
| Grenze der gedämpften Lage | im Bereich, wo die Pedalwirkung verschwindet: Abfall ab 1,5 kHz, gegen 0 dB um 2,5 kHz | L07 S. 1791 | – | gemessen (Restenergie), Zuordnung der Autoren ungefähr |

## 2. Pedalweg und Dämpferhub

| Angabe | Wert | Quelle | Zitat | Belegkraft |
|---|---|---|---|---|
| Leerweg im Pedal | rund 1–2 mm (die Anleitung sagt nicht ausdrücklich, ob an der Pedalspitze gemessen) | Kawai S. 25 | „slight lost motion in the damper pedal (approx. 1 to 2 mm)“ | Herstellerangabe |
| Hub bei vollem Pedal | gleich dem Hub durch die schwarze Taste; **keine mm-Zahl** | Kawai S. 25 | „pedal lift matches the black key lift“ | Herstellerangabe |
| Spiel bis zur Stoppleiste | 1–2 mm über dem Hub der schwarzen Taste | Kawai S. 24 | „1 to 2 mm is permissible“ | Herstellerangabe |
| Dämpfer beginnt zu steigen (über die Taste) | wenn der Hammer 23 mm vor der Saite steht, halber Hammerweg | Kawai S. 23 | „23mm (1/2 blow distance)“ | Herstellerangabe |
| Reihenfolge | der Dämpfer hebt hinten eine Spur früher ab als vorn | Kawai S. 22 | – | Herstellerangabe |
| Ganzer Pedalweg | 0,81 Zoll (20,6 mm) an einem Steinway B, 0,97 Zoll (24,6 mm) an einem anderen Flügel; 0,81 ist das untere Ende unter 9 Instrumenten | PTG-Forum, „sustain pedal height and travel“ | „the pedal travel is .81 inches (13/16")“ | von einem Techniker gemessen |
| Nötiger Hub für volle Freigabe | 1/8 Zoll (3,2 mm) genügt, 3/16 Zoll (4,8 mm) reichlich; das Fußpedal hebt gewöhnlich deutlich höher | Mechanical Music Digest 2009.04.02.05, ebenso 2008.09.27.04 (J. R. Wood) | „need not lift higher than an eighth of an inch“ | Erfahrungswert eines Technikers (Selbstspielklavier) |
| Leerweg am Klavier (upright) | rund 1/4 Zoll (6,4 mm) an der Pedalspitze | Mechanical Music Digest 2000.06.20.07 (Reblitz) | „about 1/4" before it engages them“ | Erfahrungswert; kein Flügel |
| Halbpedal-Zone | das Eigengewicht des Dämpfers wird schrittweise von der Saite genommen, zwischen Eintritts- und Austrittspunkt | Yamaha US7332670B2 | – | Patentbeschreibung |
| Beginn sicher in der Zone | nach dem ersten Ablösen weitere 1 mm Pedalweg, Bereich 1 ± 0,5 mm (das Zeichen ± ist im Text der Patentseite beschädigt) | Yamaha US8502059B2 | „by 1 millimeter … surely enters the half pedal region“ | Patentangabe |
| Zone je Dämpfer | an verschiedenen Dämpfern verschieden | Yamaha US9384720B2 | – | Patentbeschreibung |
| MIDI-Wert am Halbpunkt | 64, etwa die Mitte von 0–127 | Yamaha US7332670B2 | – | Patent, Festlegung (nicht akustisch gemessen) |
| Wirksamer Teil des Pedalwegs | rund 30–50 % des ganzen Wegs | Brauss 2006, zitiert in L10 S. 29 | „about 30% – 50% of the total range“ | Erfahrungswert, zweite Hand |
| Gegenbeispiel | an einem Yamaha G5 nur das erste Achtel des Wegs | Modartt-Forum id=11531 | „once you reach 1/8 or so of the travel“ | Nutzerangabe, ein Instrument |
| Halbpedal in einem Sample-Spieler | CC64 26–102 | VSL-Forum | – | Nutzerangabe |

**Rechenprobe (von mir, keine Quelle):** Eine Zone von 0,9–1,35 mm Dämpferhöhe (L09) gegen einen Hub von wenigstens
3–5 mm wäre rund ein Fünftel bis knapp die Hälfte des wirksamen Hubs. Der genaue Anteil hängt am Hub, der hier nicht belegt ist.

## 3. Dämpfer und Filz, mechanisch

| Angabe | Wert | Quelle | Zitat | Belegkraft |
|---|---|---|---|---|
| Kraft auf die Saite im Flügel | Schwerkraft: Eigengewicht mit Bleieinlagen im Dämpferhebel | KTH-Vorlesung Askenfelt, „timing“; Yamaha US4226158A | „pulled down by lead weights“ | Beschreibung, ohne Zahl |
| Filz-/Tuchdämpfer als Modell | 65 parallele Glieder aus Masse und Reibung, m = 1,0·10⁻² kg, c = 8,0·10² kg/s, auf 3,4–13,7 cm der Saite | J21 S. 2353–2354 | „chosen so that the measured damping effect … is“ (getroffen wird) | **vom Autor gesetzt**, an Messung angepasst; Clavichord, kein Flügel |
| Länge des Dämpfers | 98 mm an C1 | L09 S. EL53 | – | gemessen |

Ob m und c in J21 je Glied oder für den ganzen Dämpfer gelten, sagt die gelesene Stelle nicht eindeutig; der Text führt sie
als Kennwerte der Glieder ein (N parallele „dash-pots“, gekennzeichnet durch Masse und Reibung).

## 4. Auslenkung der Saite

| Angabe | Wert | Quelle | Zitat | Belegkraft |
|---|---|---|---|---|
| C4, Auslenkung piano / mezzo-forte / forte | **0,2 / 0,8 / 2 mm** | AJ88 S. 87 | „typically 0.2, 0.8, and 2 mm at p, mf, and f“ | gemessen |
| dazu Geschwindigkeit der Saite | 0,3 / 1,5 / 5 m/s | AJ88 S. 87 | „0.3, 1.5 and 5 m/s“ | gemessen |
| Messort | 40 mm vom Hammer, Saite 664 mm, Hammer 82 mm ab Agraffe (Grotrian-Steinweg 200) | AJ88 Abb. 22 S. 86 | – | gemessen |
| C4, Verlauf | Stegseite Spitze ≈ +2 mm und −2 mm, Agraffenseite ≈ +1,3 und −1,2 mm | AJ88 Abb. 22 | – | gemessen, abgelesen |
| C4 am Hammer | Spitze ≈ 1,6 mm während des Kontakts (Stärke nicht genannt) | AJ88 Abb. 29 S. 103 | – | gemessen, abgelesen |
| Zugeordnete Hammergeschwindigkeit C4 | piano 0,5, mezzo-forte 1,5, forte 4,0 m/s | CA92 S. 62, Abb. 7 | „4.0, 1.5, and 0.5 m/s“ | vom Autor gesetzt, um die Messung von AJ88 zu treffen |
| Abweichung dazu | für das mf-Beispiel in Abb. 5/6 dagegen 2,5 m/s | CA92 S. 61 | „V_H0 = 2.5 m/s“ | vom Autor gesetzt |
| C4 gerechnet | Stegseite ≈ 0,9 mm, Agraffenseite ≈ 0,45 mm, Kraft ≈ 13 N | CA94 Abb. 3 S. 1117 | – | gerechnet, abgelesen |
| Abklingen vor dem Loslassen | G3 T60 7,7–9,0 s, G2 7,3–8,4 s, also rund 7–8 dB/s | L09 Abb. 3 | – | gemessen (Schall), abgelesen |

**Umrechnung (von mir):** 7–8 dB/s sind nach 1 s ein Faktor von rund 0,40–0,45. Aus 0,8 mm (C4, mf) würden so rund
0,3–0,35 mm. Das überträgt eine Schallabnahme an G3 auf die Auslenkung an C4 und ist kein Messwert; frühe schnelle Phase
und Schwingungsrichtung fehlen darin. Für G3 selbst gibt es keine gemessene Auslenkung.

## Nicht gefunden

1. **Hub der Dämpfer bei vollem Pedal in mm vom Hersteller.** Kawai gelesen (nur „wie die schwarze Taste“). Steinway,
   Yamaha, Renner: mehrere Suchen, keine offene Quelle mit Zahl. Yamaha-Handbücher bei manualslib/manualshive geben die
   Seite für Automaten nicht frei; der Scribd-Text „Regulation of Grand Pianos“ zeigt nur das Inhaltsverzeichnis.
2. **Hebelverhältnis Pedal zu Dämpfer.** Keine Angabe. Aus den Zahlen oben nicht sauber herleitbar.
3. **Steifigkeit und Verlust des Dämpferfilzes.** Gesucht unter Dämpferfilz, Stulov, Wollfilz: nur Arbeiten zum
   Hammerfilz. In Bensa 2003 und Bilbao 2015 kommt kein Dämpfer vor.
4. **Masse des Dämpferkopfs und Auflagekraft am Flügel in g oder N.** Nur Hinweise aus Foren (rund 20 g am Tastenende)
   und Federkräfte am Klavier, alles aus Suchzusammenfassungen, nicht belegt.
5. **Letzte gedämpfte Taste.** AJ88 und L07 nennen keine Taste.
6. **Abklingraten in Tabellenform für C1, A1, D4, A4.** L09 zeigt Kurven nur für G2 und G3.
7. **Hammergeschwindigkeit bei L09.** Nicht angegeben, nur „mezzo-forte“.
8. **Gemessenes Abklingen der Auslenkung in mm in der ersten Sekunde.** Nicht gefunden, auch nicht für G3.
9. **Halbpedal-Zone in mm oder CC64 als Messung an einem Flügel.** Liang 2017 (NIME) und Fang u. a. 2025
   (arXiv 2507.04230) unterscheiden Viertel, halb, drei Viertel, voll, geben aber keinen Weg in mm.

**Nicht zugänglich (Sperren, nicht umgangen):** HAL-Dateien liefern Automaten eine Sperrseite (Chabassier Dissertation,
RT-0425, Chabassier 2013; Thorin 2014/2016); `ppi-lms.polytechnique.fr` (Thorin 2017, Parameter in Tabelle 3) antwortete
nicht; core.ac.uk 403 (Hirschkorn 2004); pubs.aip.org 403; Dissertation Liang (QMUL) kam nicht als PDF. Chabassiers
Tabelle IV ist deshalb hier nicht geprüft. Thorin 2017 ist die aussichtsreichste offene Spur für die Dämpfermasse.

## Geladene Dateien

Ordner `C:\Users\patri\AppData\Local\Temp\claude\s\209431723718\scratchpad\dl_agent\`

| Datei | URL |
|---|---|
| Lehtonen_2009_PartPedaling.pdf | https://aaltodoc.aalto.fi/server/api/core/bitstreams/b4811040-596e-4e1c-87f1-3e67f528eaa9/content |
| Lehtonen_2007_SustainPedal.pdf | https://aaltodoc.aalto.fi/server/api/core/bitstreams/45796fb4-439f-4994-9353-c554f63d304c/content |
| Lehtonen_2010_Dissertation.pdf | https://aaltodoc.aalto.fi/server/api/core/bitstreams/73d23db2-7c82-4e91-a728-4cc961799397/content |
| AskenfeltJansson_1988_QPSR.pdf | https://www.speech.kth.se/qpsr/1988/1988_29_1_031-109.pdf |
| ChaigneAskenfelt_1992_QPSR.pdf | https://www.speech.kth.se/qpsr/1992/1992_33_4_051-072.pdf |
| ChaigneAskenfelt_1994_I.pdf | https://www.math.kent.edu/~zheng/62262/piano_wave.pdf |
| Kawai_GrandRegulation.pdf (Scan, mit OCR gesucht, S. 24 und 25 am Bild geprüft) | https://portal.kawaius.com/api/media/file/Kawai_Grand_Piano_Regulation_Manual_EN.pdf |
| Jiolat_2021_Clavichord.pdf | https://www.lam.jussieu.fr/Membres/LeCarrou/Articles/A26_Jiolat_ModellingClavicorde.pdf |
| Bensa_2003_PianoString.pdf (kein Dämpfer) | https://www.math.kent.edu/~zheng/62262/piano_2.pdf |
| Bilbao_2015_Collisions.pdf (kein Dämpfer) | https://arxiv.org/pdf/1405.2589 |
| Kong_2025_PedalDepth.pdf (Autoren sind Fang, Zhang, Wang, Fujinaga; Dateiname falsch) | https://arxiv.org/pdf/2507.04230 |
| Liang_2017_PianoPedaller.pdf | https://homes.create.aau.dk/dano/nime17/papers/0062/paper0062.pdf |
| Liang_2018_Eusipco.pdf | https://new.eurasip.org/Proceedings/Eusipco/Eusipco2018/papers/1570437306.pdf |
| Masuda_2023_HammerShank.pdf (nicht ausgewertet) | https://www.jstage.jst.go.jp/article/ast/44/3/44_E2256/_pdf |
| PianosInsideOut_action.pdf (kein Pedal, nur Spielgewicht) | http://www.pianosinsideout.com/action.pdf |
| QPSR_1991_32_4_019-034.pdf, QPSR_1993_34_4_015-022.pdf (nichts zum Dämpfer) | https://www.speech.kth.se/qpsr/1991/, https://www.speech.kth.se/qpsr/1993/ |
| Yamaha_US*.html, US4226158.html u. a. | https://patents.google.com/patent/US8502059B2/en (Nummer je Datei) |
| ptg_sustain_height.html | https://my.ptg.org/discussion/sustain-pedal-height-and-travel |
| mmd_*.html | https://www.mmdigest.com/Archives/Digests/ (Datum je Datei) |
| modartt_*.html | https://forum.modartt.com/viewtopic.php?id=11531 u. a. |
| kth_askenfelt_*.html | https://www.speech.kth.se/music/5_lectures/askenflt/ |
