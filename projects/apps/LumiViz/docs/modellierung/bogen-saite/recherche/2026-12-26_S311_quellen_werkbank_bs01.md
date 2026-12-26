> **Herkunft:** Bericht der Research-Werkbank `…\cmake\LumiViz_Research`, Auftrag
> `2026-11-17_bs01_bogen_saite_quellen` (gestellt in LumiViz S202), Lauf vom 2026-11-17 (claude-opus-5-5).  
> **Unverändert abgelegt in S311** — nur dieser Kopf ist dazugekommen.  
> **PDFs:** unter `…\cmake\quellen\bogen-saite\` (Herkunft und Prüfsummen dort), im Archiv gespiegelt. Drei Dateien sind
> umbenannt, `HERKUNFT.md` nennt den alten Namen; Rau & Smith 2019 (Gitarre) ist nicht übernommen.
>
> **Gegengelesen in S311 am Seitenbild:** Askenfelt 1988, S. 9 — Abstand 40 → 20 mm, Geschwindigkeit 0,2–0,3 m/s, Kraft
> 0,5 → 2 N, Pegel rund 9 bis 10 dB: stimmt. Ebenso die Züge von Thomastik (S. 82–83, 146), Tabelle G1, Wollman u. a. 2010
> (Tab. 1 und 2), Demoucron 2010 (S. 56–57) und Askenfelt 1988, S. 2 (β-Bereich); Larsen in der Textebene.
>
> **Berichtigungen:**
>
> - **Pickering 1985, Dominant G:** Massenbelag **2,661 g/m**, nicht 2,561 (bei 400 dpi gelesen; Z₀² / T gibt 2,660).
> - **Tabelle G1, Violine D:** der gedruckte Höchstwert Z₀ 0,193 kg/s passt nicht zu seiner Zeile; aus Massenbelag und
>   Geschwindigkeit wie aus dem Zug folgt 0,314 kg/s. Die übrigen Zeilen von Violine, Viola, Cello und Kontrabass
>   (Orchester, ohne B0) stimmen auf 4 g/s.
> - **Askenfelt 1982:** 65 / 110 Hz stehen auf S. 158, der Großbass hat T1 = **81 Hz** (im Bericht „unlesbar“); die Grenzen
>   60 / 100 Hz stehen auf S. **164**, nicht 165–166.
>
> **Noch nicht am Bild gelesen:** Bissinger 2008, Coffey 2013, Guettler & Askenfelt 1997, Askenfelt 1988 S. 28, Askenfelt 1982
> Abb. 4 und die Stelle „25 dB“. Vor Gebrauch nachlesen.

---

# Bericht bs01 — Bogen-Saite: Saitendaten, Korpusmoden, Bogenparameter mit Quelle

- **Auftrag:** `auftraege/2026-11-17_bs01_bogen_saite_quellen.md` (Reihe `bogen-saite`)
- **Datum:** 2026-11-17 (zugleich Abrufdatum aller Quellen)
- **Modell:** claude-opus-5-5
- **Reichweite:** 20 Websuchen (eine davon „extended“), 1 Versuch mit `WebFetch` (403), 36 rohe Abrufe mit `curl`.
  Alles roh Gelesene liegt unter `abrufe/` mit `abrufe/INDEX.md` (URL, Größe, SHA-256), auch die Fehlerseiten.
  Seitenbilder der geprüften Stellen: `seiten/`. Eigene Rechnungen: `z0_rechnung.py` → `z0_rechnung.txt`.
- **Nicht erreicht:** Acta Acustica (edpsciences) für Evangelista & Freire 2025 und van Walstijn u. a. 2026: HTTP 403
  mit `curl` und mit `WebFetch` (Bot-Sperre, nicht umgangen). Brown 2004 (doublebassblog): 404. Smith & Woodhouse
  1999 (IOA): 404. core.ac.uk 83938784: 403. avhandlingar.se (Schoonderwaldt 2009): 403; die Dissertation habe ich
  auch in DiVA nicht gefunden. Smith & Woodhouse 2000 (JMPS) und Woodhouse 2003: keine freie Fassung gefunden.
- **Neu erreicht gegenüber `ic/quellen.md`:** **Askenfelt 1982** (KTH, unter dem Dateinamen aus dem amtlichen Index
  `qpsr_index.bib`; der alte Lauf hatte den Namen geraten und bekam 500 — der Name war richtig, der Server
  liefert heute).

**Marken:** `[wörtlich]` = selbst gelesen (Textebene oder Seitenbild, Seite genannt); `[Bild]` = am Seitenbild
geprüft; `[OCR]` = nur aus der OCR-Textebene eines Scans, Bild nicht geprüft; `[abgelesen]` = aus einer Abbildung
abgelesen (Genauigkeit genannt); `[eigene Rechnung]`; `[eigene Einschätzung]`; `[nur Zusammenfassung]`.

---

## Gelesene PDFs (Regel 12)

| Kurz | Autor(en), Jahr, Titel wie auf der ersten Seite | URL | Datei unter `abrufe/` |
|---|---|---|---|
| L1 | Larsen Strings A/S, „© Larsen Strings A/S 2018/19“: „String Tension Charts — Violin & Viola“ / „Cello“ | gewamusicusa.com/catalog/documents/Larsen-String-Tension-Charts-18.pdf | `Larsen_2018_StringTensionCharts.pdf` |
| T1 | Thomastik-Infeld, Katalog, Kapitel „Viola Strings“ (gedruckt S. 73–105); Jahr nicht gesehen | r2.gear4music.com/media/22/228426/download_228426.pdf | `Thomastik_Dominant_Viola_gear4music.pdf` |
| T2 | Thomastik-Infeld, Katalog, Kapitel Kontrabass (gedruckt S. 139–165); Jahr nicht gesehen | r2.gear4music.com/media/20/208764/download_208764.pdf | `Thomastik_Katalog_Kontrabass_gear4music.pdf` |
| G1 | „Some typical properties of bowed strings“ — ohne Autor auf der Seite; Website von Knut Guettler; Dank an Fan Tao (D'Addario) und Michel Simane (Corelli/Savarez) | knutsacoustics.com/files/Typical-string-properties.pdf | `Guettler_oJ_TypicalStringProperties.pdf` |
| G2 | „String stiffness“ — ohne Autor auf der Seite (Guettler-Website) | knutsacoustics.com/files/String-stiffness.pdf | `Guettler_oJ_StringStiffness.pdf` |
| P1 | Pickering, Norman C. (1985): „Physical properties of violin strings“, JCAS # 44, November 1985, S. 6–8 | knutsacoustics.com/files/pickering-violin-string-properties.pdf | `Pickering_1985_PhysicalPropertiesViolinStrings_CASJ.pdf` |
| A82 | Askenfelt, A. (1982): „Eigenmodes and tone quality of the double bass“, STL-QPSR 4/1982, 149–174 | speech.kth.se/qpsr/1982/1982_23_4_149-174.pdf | `Askenfelt_1982_EigenmodesDoubleBass_QPSR.pdf` |
| A88 | Askenfelt, A. (1988): „Measurement of the bowing parameters in violin playing“, STL-QPSR 1/1988, 1–30 | speech.kth.se/qpsr/1988/1988_29_1_001-030.pdf | `Askenfelt_1988_BowingParametersViolin_QPSR.pdf` |
| GA97 | Guettler, Knut; Askenfelt, Anders (1997): „On the kinematics of spiccato bowing“, TMH-QPSR 2-3/1997, 47–52 | speech.kth.se/qpsr/1997/1997_38_2-3_047-052.pdf | `Guettler_Askenfelt_1997_KinematicsSpiccato_TMH-QPSR.pdf` |
| B08 | Bissinger, George (2008): „Structural acoustics of good and bad violins“, JASA 124(3), 1764ff. | strad3d.org/files/bissinger/JASA%202008%20Struct%20Acoust%20good%20bad%20violins.pdf | `Bissinger_2008_StructuralAcousticsGoodBadViolins_JASA.pdf` |
| W10 | Wollman, Indiana; Smith, John; Wolfe, Joe (2010): „The low down on the double bass: looking for the effects of torsional modes“, ISMA 2010 | phys.unsw.edu.au/jw/reprints/WollmanISMA2010.pdf | `Wollman_Smith_Wolfe_2010_ISMA.pdf` |
| D10 | Demoucron, Matthias (2010): „The Violinist's Bestiary: Characterizing bowing parameters of technical bow strokes“, Proc. 2nd Vienna Talk, 55–58 | viennatalk.mdw.ac.at/papers/Pap_01_50_Demoucron.pdf | `Demoucron_2010_ViennaTalk_Pap_01_50.pdf` |
| C13 | Coffey, John (2013): „The Air Cavity, f-holes and Helmholtz Resonance of a Violin or Viola“ (Eigenveröffentlichung, nicht begutachtet) | lisafea.com/pdf/JMC-Helmholtz_Resonance--Re-ct2.pdf | `lisafea_JMC_HelmholtzResonance_ViolinViola.pdf` |
| — | Guettler, K. (2010): „Bowing gesture analysis for whom, why, and how?“, 2nd Vienna Talk — keine neuen Zahlen | viennatalk.mdw.ac.at/papers/Pap_01_20_Guettler.pdf | `Guettler_2010_ViennaTalk_Pap_01_20.pdf` |
| — | Schoonderwaldt, E. (2010): „Control and coordination of complex bowing patterns“, 2nd Vienna Talk — Zahlen nur in Abbildungen | viennatalk.mdw.ac.at/papers/Pap_01_11_Schoonderwaldt.pdf | `Schoonderwaldt_2010_ViennaTalk_Pap_01_11.pdf` |
| — | Pàmies-Vilà, M. u. a. (2024): „A method for the reproduction of cello bow kinematics using a robotic arm and …“, Acta Acustica 8, 45 — nur Fehlermaße des Roboters, keine Spielwerte | pub.mdw.ac.at/pubmdw/publication/f68cb429-…/pdf | `pubmdw_f68cb429.pdf` |
| — | Giampiccolo, R. u. a. (2026): „Eigensystem Realization of Violin Bridge Admittances“, DAFx26 — nur Fehlermaße, keine Modentabelle | dafx.de/paper-archive/2026/papers/DAFx26_paper_41.pdf | `DAFx26_paper_41.pdf` |
| — | Rau, M.; Smith, J. O. (2019): „Measurement and modeling of a resonator guitar“, ISMA 2019 — **Fehlgriff** (Gitarre), nicht verwendet | ccrma.stanford.edu/~mrau/papers/ISMA2019_Rau_Smith.pdf | `Rau_Smith_2019_ISMA.pdf` |
| — | Pickering, N. (1986): „Elasticity of violin strings“, JCAS 46 — geladen, **nicht ausgewertet** (Scan) | knutsacoustics.com/files/pickering-elasticity-of-violin-strings.pdf | `Pickering_1986_ElasticityViolinStrings_CASJ.pdf` |

Lokal gelesen (nur durchsucht): Maestre, Scavone & Smith 2013 und Russo, Ducceschi & Bilbao 2022 in
`…\cmake\quellen\bogen-saite\` — Maestre zeigt Viola und Cello nur in Abb. 7/8, ohne Zahlentabelle; Russo nennt nur
eine Cello-D-Saite aus seiner Ref. [13].

---

## Lücke 1 — Saitendaten Viola und Kontrabass

**Antwort: teilweise belegt.** Zug und Mensur jetzt aus den **Herstellerkatalogen selbst** (statt Händlerseiten);
Massenbelag und Z₀ für alle vier Instrumente als **Bandbreite** aus G1. **Biegesteife für Viola und Kontrabass nicht
gefunden** (weder Durchmesser noch E-Modul in den Katalogen).

### 1a Zug je Saite (Katalog)

| Instrument | Satz | Saite | Zug kg | Mensur | Quelle, Seite | Marke |
|---|---|---|---|---|---|---|
| Viola | Thomastik Dominant 141 medium | A (136) | 6,0 | 37 cm („Viola 4/4 – 37 cm \| 14½"") | T1, gedr. S. 82–83 (PDF-S. 6), Tabelle „Gauges“ | [wörtlich][Bild] |
| Viola | dto. | D (137, Alu) | 5,0 | dto. | dto. | [wörtlich][Bild] |
| Viola | dto. | D (137A, Silber) | 5,1 | dto. | dto. | [wörtlich][Bild] |
| Viola | dto. | G (138) | 4,8 | dto. | dto. | [wörtlich][Bild] |
| Viola | dto. | C (139) | 4,9 | dto. | dto. | [wörtlich][Bild] |
| Viola | Dominant light / heavy | A · D · D(137A) · G · C | 5,0 · 4,3 · 4,4 · 4,4 · 4,7 / 6,4 · 5,6 · 5,8 · 5,2 · 5,2 | dto. | dto. | [wörtlich][Bild] |
| Viola | Larsen Original medium | A · D · G · C | 8,2 · 4,9 · 5,0 · 5,0 | „Free vibrating length: 370 mm“, 440 Hz | L1, S. 1 | [wörtlich] (Textebene) |
| Viola | Larsen Original strong | A · D · G · C | 8,4 · 5,6 · 5,3 · 5,2 | dto. | L1, S. 1 | [wörtlich] |
| Kontrabass | Thomastik Spirocore 3885 medium (Orchester ¾) | G (3885,2) · D (,3) · A1 (,4) · E1 (,5) | 30,5 · 31,0 · 32,0 · 33,0 | „Double Bass Orchestra ¾ – 104–106 cm \| 41–41.7"" | T2, gedr. S. 146 (PDF-S. 5) | [wörtlich][Bild] |
| Kontrabass | Spirocore 3885 light („w“) | G · D · A1 · E1 | 27,5 · 28,0 · 29,0 · 30,0 | dto. | dto. | [wörtlich][Bild] |
| Kontrabass | Spirocore 3885,1 (hohes c) / ,6 (C1) / ,7 (H2) | | 29,0 / 33,0 / 32,0 (medium) | dto. | dto. | [wörtlich][Bild] |

Die Zahlen der Vorlage (Dominant 141, Spirocore 3885) sind damit **an der Herstellerquelle bestätigt**. Abweichung:
Thomastik nennt für Dominant **37 cm**, nicht 375 mm; für Spirocore ¾ **104–106 cm**, nicht genau 106 cm. Der
Katalog sagt zur Zugangabe [wörtlich, T1 S. 83]: „All catalog numbers are medium tension.“ Die 4/4-Spirocore-Seite
(110 cm, T2 gedr. S. 144) ist vorhanden, aber nicht ausgewertet.

### 1b Massenbelag, Wellengeschwindigkeit, Z₀ — gemessene Bandbreiten (G1)

G1, einzige Seite, Tabelle „Some typical properties of bowed strings“ [wörtlich][Bild]. Einheit Z₀ dort g/s
(hier in kg/s umgerechnet, ÷1000). Für die Viola und den Kontrabass ist es die einzige gefundene Quelle mit μ.

| Instrument | Saite | f Hz | Mensur cm | μ g/m | c m/s | Z₀ kg/s | Zug N |
|---|---|---|---|---|---|---|---|
| Viola | A4 | 440,0 | 37,5 | 0,56–0,92 | 330,00 | 0,184–0,304 | 60,6–100,2 |
| Viola | D4 | 293,7 | 37,5 | 0,98–1,25 | 220,27 | 0,220–0,276 | 47,6–60,7 |
| Viola | G3 | 196,0 | 37,5 | 2,20–2,81 | 147,00 | 0,324–0,413 | 47,6–60,7 |
| Viola | C3 | 130,8 | 37,5 | 4,95–6,31 | 98,10 | 0,485–0,619 | 47,6–60,7 |
| Kontrabass Orchester | G2 | 98,0 | 106,0 | 5,98–7,25 | 207,8 | 1,242–1,506 | 258,0–312,8 |
| Kontrabass Orchester | D2 | 73,4 | 106,0 | 10,96–13,12 | 155,6 | 1,705–2,041 | 265,3–317,6 |
| Kontrabass Orchester | A1 | 55,0 | 106,0 | 20,45–23,88 | 116,6 | 2,384–2,785 | 278,0–324,7 |
| Kontrabass Orchester | E1 | 41,2 | 106,0 | 37,32–44,12 | 87,3 | 3,260–3,854 | 284,7–336,6 |
| Kontrabass Orchester | B0 | 30,9 | 106,0 | 68,81–81,35 | 65,5 | 4,507–5,329 | 295,3–349,1 |
| Cello | A3 · D3 · G2 · C2 | 220 · 146,9 · 98 · 65,4 | 69,0 | 1,50–1,92 · 2,94–3,57 · 6,38–7,56 · 14,33–16,98 | | 0,456–0,584 · 0,597–0,725 · 0,863–1,023 · 1,293–1,532 | |
| Violine | E5 · A4 · D4 · G3 | | 32,8 | 0,38–0,48 · 0,58–0,75 · 0,92–1,63 · 2,12–3,09 | | 0,165–0,210 · 0,167–0,217 · 0,178–0,193 · 0,272–0,397 | |

(Kontrabass Solostimmung A2/E2/B1/F♯1 steht ebenfalls in G1 und ist hier weggelassen.)

### 1c Eigene Rechnung: Z₀ und μ aus den Katalogzügen

`z0_rechnung.py`, Z₀ = T/(2Lf), μ = T/(2Lf)², g = 9,80665 m/s², gleichstufig A4 = 440 Hz [eigene Rechnung]:

| Instrument, Satz, L | Saite | T N | Z₀ kg/s | μ g/m | in G1-Band? |
|---|---|---|---|---|---|
| Viola Dominant, 0,37 m | A4 · D4 · G3 · C3 | 58,8 · 49,0 · 47,1 · 48,1 | 0,181 · 0,226 · 0,325 · 0,496 | 0,56 · 1,04 · 2,24 · 5,13 | A knapp darunter (0,184), D/G/C am unteren Rand |
| Viola Larsen, 0,37 m | A4 · D4 · G3 · C3 | 80,4 · 48,1 · 49,0 · 49,0 | 0,247 · 0,221 · 0,338 · 0,507 | 0,76 · 1,02 · 2,33 · 5,23 | alle im Band |
| Kontrabass Spirocore medium, 1,06 m | G2 · D2 · A1 · E1 | 299,1 · 304,0 · 313,8 · 323,6 | 1,440 · 1,953 · 2,691 · 3,705 | 6,93 · 12,55 · 23,08 · 42,41 | alle im Band |
| Kontrabass Spirocore medium, 1,04 m | dto. | dto. | 1,467 · 1,991 · 2,743 · 3,776 | 7,20 · 13,04 · 23,98 · 44,06 | alle im Band |

Die Z₀ der Vorlage (Viola 0,49 · 0,32 · 0,22 · 0,18; Kontrabass 3,71 · 2,69 · 1,95 · 1,44 kg/s) stimmen mit der
Rechnung aus dem Katalog überein und liegen **innerhalb der gemessenen Bänder von G1**, bei der Viola am unteren
Rand [eigene Rechnung]. Zum Befund „Viola C3 schwingt bei pp nicht“ (offen.md Z. 11): **Z₀ = 0,49 kg/s ist kein
Ausreißer** — G1 nennt 0,485–0,619 kg/s für die C-Saite [eigene Einschätzung: die Ursache ist eher am Korpus oder an
der Reibstelle zu suchen als an Z₀].

### 1d Violine (nur, wo die Vorlage keine Quelle nennt): Pickering 1985

P1, gedr. S. 7, Tabelle „Physical constants of violin strings“ [wörtlich][Bild, 130 dpi; Ziffern im Scan klein,
vor Übernahme am Bild nachlesen]. Messung an einem Prüfstand mit Stegabstand 329 mm (S. 6); Zug „at exact
frequencies of 196.0, 293.7, 440.0, and 659.3“ (S. 7). Spaltenfaktoren laut Fußnote: Durchmesser in Zehntel-mm;
„Multiply wave impedance by ten for cgs units. Figures listed are in Newton-seconds per meter times 100“; „Relative
mass is actual weight per cm. in milligrams“.

| Saite (Dominant) | Ø max/min mm | Zug N | Z₀ kg/s | μ g/m | Torsionssteife (Spalte, Einheit g·cm/rad) | Abweichung Teiltöne 2…8 in Cent |
|---|---|---|---|---|---|---|
| E (1 = umsponnener Stahl) | 0,315 / 0,307 | 72,56 | 0,1666 | 0,383 | 15,57 | 0, −1, 0, 2, 1, 1, 6 |
| A (3 = Perlon) | 0,686 / 0,676 | 56,25 | 0,1936 | 0,666 | 24,85 | 1, 3, 5, 6, 5, 10, 10 |
| D (3) | 0,801 / 0,795 | 43,72 | 0,2254 | 1,162 | 42,58 | −2, 1, −2, 3, 0, 2, 3 |
| G (3) | 0,808 / 0,803 | 44,57 | 0,3443 | 2,561 | 28,36 | 1, 0, 1, 3, 1, 4, 4 |

Probe [eigene Rechnung]: T/(2·0,329 m·f) ergibt für E 0,167, A 0,194, D 0,226, G 0,346 kg/s — passt zur Spalte. Die
Vorlage (Violine G 0,34 · A 0,19) ist damit an einer Messung belegt. Die Teilton-Abweichungen schwanken im
Vorzeichen; als Obergrenze für die Inharmonizität: mit Δcent ≈ 866·B·(n²−1) gibt der 8. Teilton der Dominant-G
(4 Cent) B ≲ 7·10⁻⁵, der A-Saite (10 Cent) B ≲ 2·10⁻⁴ [eigene Rechnung; nur Größenordnung]. Die Spalte
„Damp.“ (Torsionsdämpfung, Faktor 100) habe ich nicht gedeutet — Einheit im gelesenen Teil nicht erklärt.

---

## Lücke 2 — Korpusmoden mit Güte und Stärke

**Antwort: teilweise (nur Frequenzen).** Neue **Frequenzen** für Kontrabass (vier Instrumente, Askenfelt 1982),
Violine (17 Instrumente, Bissinger 2008) und Viola (A0 an fünf Instrumenten, Coffey 2013, nicht begutachtet).
**Güte und Admittanz in s/kg für Viola, Kontrabass und Cello nicht gefunden**; Askenfelt 1982 zeigt die Admittanz nur
**relativ** (10 dB/Teilung, ohne Bezugswert).

| Instrument | Größe | Zahl | Einheit | Quelle, Seite | Marke |
|---|---|---|---|---|---|
| Kontrabass (G. Reinel 1975) | A0 / T1 | 68 / 110 | Hz | A82, Fig. 4, gedr. S. 157 (PDF-S. 11) | [wörtlich][Bild] |
| Kontrabass (E. Wilfer 1968) | A0 / T1 | 64 / 114 | Hz | dto. | [wörtlich][Bild] |
| Kontrabass (B. Lang 1940) | A0 / T1 | 58 / 82 | Hz | dto. | [wörtlich][Bild] |
| Kontrabass (S. Dallinger, Wien 1804; „high quality“) | A0 / T1 | 60 / 98 | Hz | dto. | [wörtlich][Bild] |
| Kontrabass, „normal size“, typisch | A0 / T1 | 65 / 110 | Hz | A82, PDF-S. 9 (Text „Typical frequencies of the Helmholtz resonance (A0) and the first top plate resonance (T1) for basses of normal size are 65 Hz and 110 Hz“) | [OCR] |
| Kontrabass (Großbass des Violin-Oktetts, 214 cm) | A0 | 42 | Hz | dto. (T1 im OCR unlesbar) | [OCR] |
| Kontrabass, „wünschenswert“ | A0 ≤ 60, T1-C3-C4-Gruppe ≤ 100 | | Hz | A82, gedr. S. 165–166 („not higher than 60 Hz and the T1-C3-C4 group not higher than 100 Hz“) | [OCR] |
| Kontrabass | Messrichtung | Antrieb am Steg auf der E-Saiten-Seite, parallel zur Decke; Saiten gedämpft | — | A82, PDF-S. 6 | [OCR] |
| Kontrabass | Admittanz | nur relativ: „Input admittance level (10 dB/DIV)“, „The horizontal lines correspond to the same admittance level“ | — | A82, Fig. 4 | [wörtlich][Bild] |
| Violine (17 Instr.) | A0 | 275 ± 9 (253–282) | Hz | B08, S. 1767 | [wörtlich][Bild] |
| Violine | A1 | 469 ± 19 (430–494) | Hz | dto. | [wörtlich][Bild] |
| Violine | CBR | 407 ± 31 (363–452) | Hz | dto. | [wörtlich][Bild] |
| Violine | B1− | 475 ± 16 (439–500) | Hz | dto. | [wörtlich][Bild] |
| Violine | B1+ | 541 ± 22 (511–591) | Hz | dto. | [wörtlich][Bild] |
| Violine | Gesamtdämpfung | Potenzgesetz ζ_tot = C·f^x, x = −0,40 (Plowden-Titian), −0,45 ± 0,05 (früher); C nur in Fig. 4 | — | B08, S. 1767 | [wörtlich][Bild] |
| Violine | Einfluss des Spielers | „when the violinist holds the violin, ζfix dominates ζtot“ | — | B08, S. 1768 | [wörtlich] (Textebene) |
| Viola 15½" / 16¼" / 16½" / Tertis | A0 (beide f-Löcher offen) | 244 / 220 / 228 / 208 | Hz | C13, Table 2, S. 12 | [wörtlich][Bild] |
| Viola 16½" | A0 / A1 / höhere | 224 / 390 / 455, 950, 995 (±5) | Hz | C13, S. 12 | [wörtlich][Bild] |
| Violine (Schallabstrahlung) | A0 Halbwertsbreite | 28 Hz („from 249 to 277 Hz, 11% of the resonance centre frequency“) | Hz | C13, S. 12 | [wörtlich][Bild] |
| Violine | Güte A0 daraus | ≈ 9,4 (f/Halbwertsbreite) bzw. ≈ 16 (Coffeys eigene Formel (14), Q ≈ √3·f₀/FWHH, S. 25) | — | aus C13 | [eigene Rechnung] — gilt für den abgestrahlten Schall, nicht für die Stegadmittanz |
| Violine (Bezug für die Grundton-Schwäche) | Grundton im tiefsten Register | „about 25 dB weaker than the strongest partial (Meyer 1972)“ | dB | A82, Abschnitt „Radiated spectra“ (gedr. S. ~166) | [OCR], Sekundärzitat |

Bezug zur Vorlage [eigene Einschätzung]:
- **Viola:** die Vorlage setzt die tiefste Mode auf 210 Hz (Violine × 0,77). Gemessene A0 an fünf Violen 208–244 Hz
  (C13) — die Vorlage liegt am unteren Rand. Die 210-Hz-Mode der Vorlage liegt knapp über G3 (196 Hz); Coffey nennt
  für die 16½"-Viola A0 224 Hz, A1 390 Hz.
- **Kontrabass:** die Vorlage (A0 66, T1 115 Hz) entspricht Askenfelts „typisch 65/110 Hz“; die vier gemessenen
  Bässe streuen A0 58–68 Hz, T1 82–114 Hz. Güte und Stärke bleiben **übertragen**.
- **Violine:** B08 bestätigt die Frequenzen der Vorlage (272,5 · 407 · 475 · 541 Hz) fast genau als Mittelwerte von
  17 Instrumenten. Stärken: weiter nicht als Zahl gefunden.

---

## Lücke 3 — Bogenparameter beim Spiel

**Antwort: teilweise belegt — für die Violine.** Viola, Cello (außer Chudy, schon in der Vorlage) und Kontrabass:
keine neuen gemessenen Werte gefunden.

| Instrument | Größe | Zahl | Einheit | Quelle, Seite | Marke |
|---|---|---|---|---|---|
| Violine, leere G, détaché, ganze Noten ≈ 2 s, 2 Spieler | Abstand Bogen–Steg | ≈ 40 (piano) → 20 (forte); Streuung 10 bzw. 20 | mm | A88, gedr. S. 9 (PDF-S. 11), (a) | [wörtlich][Bild] |
| dto. | v_B | 0,2–0,3, etwa gleich über die drei Stufen; Streuung > 0,1 | m/s | A88, S. 9, (b) | [wörtlich][Bild] |
| dto. | Bogenkraft | ≈ 0,5 (piano) → 2 (forte); Streuung bis 0,5 in forte | N | A88, S. 9, (c) | [wörtlich][Bild] |
| dto. | Pegelabstand f→mf / mf→p | 5 und 6 / 4 und 3 (je Spieler); gesamt ≈ 9, bei Wiederholung 10 | dB | A88, S. 9, (d) | [wörtlich][Bild] |
| Violine, allgemein | Abstand Bogen–Steg typisch | 10–20 (forte), 20–30 (mezzoforte), 30–50 (piano); sul ponticello „a few millimeters“, sul tasto bis 60 | mm | A88, gedr. S. 28 (PDF-S. 30), Summary | [wörtlich][Bild] |
| dto. | v_B üblich / Extreme | 0,2–0,4 / 0,1 bis ≈ 1,5 | m/s | dto. | [wörtlich][Bild] |
| dto. | größte Pegeländerung nur über Abstand / nur über v_B / gesamt | 13 / 23 / 37 | dB | dto. | [wörtlich][Bild] |
| dto. | Bogenkraft | „increased continuously with increasing dynamic level, essentially following the trend for the lower limit in bow force given by classic theory“ | — | dto. | [wörtlich][Bild] |
| dto. | β-Bereich | Extreme ≈ 1/50 (6 mm) und 1/5; üblich 1/30 (11 mm) bis 1/6 (55 mm), „potential shift in dynamic level of 14 dB (Meyer …)“; Bezugsmensur 327 mm | — | A88, PDF-S. ~5 | [OCR] |
| dto. | Bogenhaarbreite | 8 | mm | A88 (OCR-Zeile „The width of the bow hair was 8 mm“) | [OCR] |
| Violine, Sautillé (G auf D-Saite, mf, 90 bpm) | Kraftmaximum je Aufprall | „around 0.74 N here“ | N | D10, S. 56 | [wörtlich][Bild] |
| Violine, Sautillé, Modell | Kraft: zwei Kosinus-Hälften F(t) = A_i[cos(2π f_i(t − T_max)) + O_i]; Geschwindigkeit: V(t) = V_max·sin(π(t − T₀)/T_bs) | — | D10, Fig. 2/3, S. 56 | [wörtlich][Bild] |
| Violine, Sautillé, p / mf / f, 90 bpm | Kraftmaximum (Median) | ≈ 0,25 / 0,65 / 2,1 | N | D10, Fig. 4 oben, S. 57 | [abgelesen, ±0,1 N] |
| dto., 150 bpm | Kraftmaximum (Median) | ≈ 0,45 / 1,85 / 3,3 | N | dto. | [abgelesen, ±0,1 N] |
| dto., 90 bpm | Geschwindigkeitsamplitude V_max (Median) | ≈ 8 / 33 / 75 | cm/s | D10, Fig. 4 unten | [abgelesen, ±3 cm/s] |
| dto., 150 bpm | V_max (Median) | ≈ 28 / 50 / 60 | cm/s | dto. | [abgelesen, ±3 cm/s] |
| dto. | Text dazu | „the values range from around 0.5 N in piano to more than 3 N in forte“ | N | D10, S. 57 | [wörtlich][Bild] |
| Violine, schnelles Martelé | Kraftverlauf je Strich | „rapidly decreased from about 1.5 N to less than 0.5 N“; Modell: konstanter „pinch“-Teil, dann Sinusabfall auf F_min; Geschwindigkeit bis ≈ 1,2 m/s in Fig. 6 (Dauer T ≈ 0,32 s) | — | D10, S. 57, Fig. 5/6 | [wörtlich][Bild]; Fig.-Werte [abgelesen] |
| Violine, Spiccato (gemessen, gegriffene D-Saite, Berufsspieler) | Wiederholrate | „close to 11 notes/s, corresponding to sixteenth notes at metronome tempo M.M. = 160“ | Noten/s | GA97, gedr. S. 50 | [wörtlich] (Textebene) |
| Violine, Spiccato (Simulation, leere G 196 Hz) | Ansteuerung | v_B = C₁·sin(πt/(30T₀)), f_Z = C₂ + C₃·cos(πt/(15T₀) − φ) für f_Z ≥ 0, sonst 0; „A maximum of 30 nominal periods is possible for each bow stroke“ | — | GA97, gedr. S. 47 | [Bild] — **im PDF selbst sind die Zeichen verfälscht** (π als „≠“, der Phasenterm fehlt in der Darstellung, „112Υ“ für 112°); Formel nach dem Text rekonstruiert, nicht voll gegengeprüft |
| dto. | günstigster Phasenversatz Kraft gegen Geschwindigkeit | 53° („optimal“); bei 40° nur ein geräuschhafter Ansatz, über 53° viele | ° | GA97, Text S. 48–49 | [wörtlich] (Textebene, Seite nicht am Bild geprüft) |
| Violine | Annahmegrenzen des Ansatzes | „ca 90 and 50 ms“ | ms | Guettler 2010 (Vienna), S. 82 | [wörtlich] (Textebene) — schon in der Vorlage (Guettler & Askenfelt 1997) |

Nicht gefunden: Bogenwechsel-Dauer als Messwert (Guettler 2010 sagt nur qualitativ, beim guten Spiccato geschehe der
Bogenwechsel erst nach dem Aufsetzen); Tremolo- und Col-legno-Messungen; Bogenparameter je Dynamik für Viola,
Cello, Kontrabass. Schoonderwaldt 2009 (Dissertation, Violine **und Viola**) wäre die Quelle — nicht erreicht.

---

## Lücke 4 — Dämpfer (Sordino)

**Antwort: nicht gefunden (über den Bestand hinaus).** Die einzige weitere Messung mit Bandwerten — Evangelista &
Freire 2025 (Acta Acustica 9, 45, CC BY nach Crossref [nur Zusammenfassung]) — war gesperrt (403 bei `curl` und
`WebFetch`). Die Suchmaschine nennt aus dem Artikel nur Mechanismen (zusätzliche Masse senkt die Stegresonanz)
[nur Zusammenfassung]. Bestand bleibt Elie u. a. 2014 (−5 … −13 dB in 1–2,5 kHz).

---

## Lücke 5 — Güte der Saite und thermische Reibung

**Antwort: teilweise (Torsion), sonst nicht gefunden.**

| Instrument | Größe | Zahl | Einheit | Quelle, Seite | Marke |
|---|---|---|---|---|---|
| Kontrabass, E1-Saiten auf einem Bass (Helicore H614 ×2, Flexocor, Darm E #450) | Güte 1. / 2. Torsionsmode | Helicore #1: 21,5 / 25,5; Helicore #2: 21 / 27; Flexocor: 16 / 13,5; Darm: 18 / 16 | — | W10, Table 1, S. 5 | [wörtlich][Bild] |
| dto. | Bandbreite Δω 1. / 2. Mode | 14,5 / 23; 16 / 25; 23 / 56; 18 / 43 | (Einheit in der Tabelle nicht genannt) | dto. | [wörtlich][Bild] |
| Kontrabass, E1 gestimmt 37,7–41,9 Hz | erste Torsionsfrequenz, Verhältnis γ zur Transversalen | Helicore 465 / 294 / 322 Hz (γ 11,5 / 7 / 8,5); Flexocor 412 Hz (γ 10) | Hz, — | W10, S. 3 | [wörtlich][Bild] |
| dto. | Spielbarkeit über γ | Flexocor (γ 10) bewertet 3,9/5 beim Ansatz, die anderen 2,4–2,8 | — | W10, Table 2, S. 5 | [wörtlich][Bild] |
| Violinfamilie, Guettler | Torsions- zu Transversalgeschwindigkeit | „for homogeneous gut strings … about two torsional reflections for each transverse one; for synthetic core, typically 5 to 6, and for homogeneous steel strings, between 7 and 8“; Simulation mit Verhältnis 5,5 und Impedanzverhältnis 2,5 | — | G2, S. 2 | [wörtlich] (Textebene) |

Nicht gefunden: Abklingen des Pizzicato bzw. innere Güte je Saitentyp mit Zahl (gesucht: Websuche, G2, P1 — P1 hat
eine Torsionsdämpfung, keine Transversalgüte); Stoffwerte des Kolophoniums (Smith & Woodhouse 1999 IOA: 404;
Smith & Woodhouse 2000 JMPS 48(8), 1633–1681 [nur Zusammenfassung, bibliographisch]: keine freie Fassung; van Walstijn
u. a. 2026: 403).

---

## Ladeliste (gesperrt oder nicht erreicht; nichts davon geladen)

| Vorschlag Dateiname | URL / Fundort | Größe | Lizenz / Vermerk | wozu |
|---|---|---|---|---|
| `Evangelista_Freire_2025_PracticeMutes_ActaAcustica.pdf` | acta-acustica.edpsciences.org/articles/aacus/pdf/2025/01/aacus250004.pdf | ? | CC BY 4.0 [nur Zusammenfassung, Crossref laut Vorbericht]; 403 (Bot-Sperre) | Lücke 4: Dämpfer in dB je Band |
| `vanWalstijn_2026_ThermalElastoPlasticFriction_ActaAcustica.pdf` | acta-acustica.edpsciences.org/articles/aacus/pdf/2026/01/aacus260048.pdf | ? | CC BY 4.0 [nur Zusammenfassung]; 403 | Lücke 5: thermisches Reibmodell, vermutlich mit Stoffwerten |
| `Schoonderwaldt_2009_MechanicsAcousticsViolinBowing_Diss.pdf` | KTH, Trita-CSC-A 2008:20 (avhandlingar.se: 403; DiVA-Eintrag nicht gefunden) | ? | nicht gesehen | Lücke 3: Bogenparameter Violine und Viola |
| `Smith_Woodhouse_2000_TribologyRosin_JMPS.pdf` | J. Mech. Phys. Solids 48(8), 1633–1681 | ? | Verlag (Bezahlschranke vermutet) | Lücke 5: Stoffwerte Kolophonium |
| `Brown_2004_DoubleBass_Diss.pdf` | doublebassblog.org/downloads/2004_Brown_WEB_Dissertation.pdf (404) | ? | nicht gesehen | Lücke 2: Kontrabass-Stegmobilität |
| `Bissinger_2003_ModalAnalysisViolinOctet_JASA.pdf` | JASA 113, 2105–2113 (nicht gesucht nach freier Fassung außer strad3d.org) | ? | ASA | Lücke 2: Moden und Dämpfung von acht Größen (Viola-, Cello-, Bassgrößen) |
| `Askenfelt_1986_BowMotionForce_JASA.pdf` | JASA 80 (1986) | ? | ASA, nicht frei gefunden | Lücke 3 |

Datensätze: keine neuen gefunden.

---

## Liste der Abweichungen und Grenzen (Regel 9, 3)

- G1 nennt keinen Autor und kein Datum auf der Seite; Zuordnung zu Guettler nur über die Website [eigene
  Einschätzung].
- Askenfelt 1982 und 1988 sind Scans; Werte mit `[OCR]` sind nicht am Bild geprüft. Geprüft am Bild: A82 Fig. 4,
  A88 S. 9 und S. 28.
- Demoucron 2010 Fig. 4: Mediane aus Boxplots abgelesen (Rasterweite der Achse 1 N bzw. 20 cm/s; Ablesegenauigkeit
  ±0,1 N, ±3 cm/s).
- GA97: Formel im PDF selbst mit verfälschten Zeichen, Phasenterm aus dem Text ergänzt.
- Pickering 1985: Tabelle bei 130 dpi gelesen; einzelne Ziffern (z. B. 43,72 / 44,57 N) vor Übernahme an höherer
  Auflösung nachlesen.
- Coffey 2013 ist eine nicht begutachtete Eigenveröffentlichung.

## Was nicht geliefert ist — und was die LumiViz-Sitzung prüfen sollte

1. **Güte und Stärke (s/kg) der Korpusmoden von Viola, Cello (außer der Wolf-Mode) und Kontrabass:** nicht
   gefunden; nur Frequenzen. Gesucht: Websuche (5 Anfragen), strad3d.org (Artikelindex), KTH-Index, lokale PDFs.
   Ein Modalfit an eigenen Daten (CNSM für die Violine) bleibt der Weg; für Viola und Kontrabass gibt es keine
   offene Admittanzmessung, die ich gefunden habe.
2. **Biegesteife B für Viola und Kontrabass:** nicht gefunden; für die Violine nur die Obergrenze aus P1.
3. **Bogenparameter Viola, Cello, Kontrabass je Dynamik:** nicht gefunden (über Chudy hinaus).
4. **Dämpfer, Saitengüte (transversal), Kolophonium-Stoffwerte:** nicht gefunden; Quellen gesperrt.
5. **Nachprüfen:** die `[OCR]`-Werte aus A82 (65/110 Hz, Grenzen 60/100 Hz) und A88 (β-Bereich) am Seitenbild; die
   Pickering-Zeilen an höherer Auflösung; ob die Mensur der Viola in der Vorlage auf 370 mm (Thomastik, Larsen)
   gehen soll — Z₀ ändert sich dadurch um gut 1 % (0,490 → 0,496 kg/s an C3) [eigene Rechnung].
