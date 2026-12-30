# Bogen und Saite (Klasse 3) — der Kern `bowedString`

> **Seit:** S182 (2026-11-09), Auflösung von InstrumentsCalculation (AU1 a); gebaut S311–S323, Stufe 36.  
> **Zweck:** was LumiViz von der Klasse 3 rechnet, woher die Werte kommen, wie es geprüft ist, was es kostet und was offen ist.  
> **Entscheide:** [`audio/Instrumente_IC_Konzept.md`](../../audio/Instrumente_IC_Konzept.md) §6b (Teilplan 36, BO1 a bis BO52 a); Abschluss im
> [Übernahme-Journal](../anbindung-ic/Uebernahme_Journal.md) §6h (J105).  
> **Stand:** 2026-12-30 (S323) — Stufe 36 erledigt, nicht gehört; Lauf am Stufenende: Release-clang ohne ganze Stücke 2340 / 2340 (Unit 1138, Integration 784, Referenz 418; 27 min), Testing-MSVC die betroffenen Fälle (Unit 1138 / 1138, Leser in der Integration 122 / 122, `*36-*` in der Referenz 31 / 31)

## Was LumiViz rechnet

Ein Kern für alle Streichinstrumente. Die Saite ist die Summe ihrer Schwingungen, quer und in Torsion (BO10 a). Der Bogen greift an einer frei
wählbaren Stelle an, mit einer Reibung, die von der Temperatur des Kolophoniums abhängt (BO6 a). Der Körper ist gemessen und hängt am Steg. Aus
der Vorlage von InstrumentsCalculation ist nichts übernommen: Sie spielte nur 240 von 507 Tönen mit der richtigen Bewegung der Saite (BO1 a).

| Datei | Körper | Umfang | Pegel der Datei |
|---|---|---|---|
| `violin` | `violin_stoppani`, Stegadmittanz aus dem CNSM-Datensatz (BO11 a) | 55–105 | 1,2937 |
| `viola` | nach Maestre u. a. 2013 (BO15 a) | 48–96 | 1,5997 |
| `cello` | nach Mansour 2016 (BO13 a) | 36–84 | 2,9717 |
| `violin_section` | acht Spieler auf den drei Violinen `violin_stoppani`, `violin_levaggi`, `violin_klimke` (BO39 a) | wie `violin` | 0,8186 |
| `viola_section`, `cello_section` | je acht Spieler auf dem einen Körper | wie solo | 1,1529 / 2,2733 |
| `double_bass`, `double_bass_section` | nach Daten von Rau u. a. 2023, **nur lokal** (BO16 a) | 28–72 | 11,6829 / 7,7965 |

Die Dateien des Kontrabasses liegen in `asset/loop/local/`, bis die Lizenz der Daten geklärt ist. `.gitignore` und der Fall
`Instrument sources 36-10d` halten sie aus Repo und Paket.

## Werte und ihre Herkunft

| Größe | Wert | Quelle | Belegkraft |
|---|---|---|---|
| Saiten: Länge, Masse, Zug, Steife, Verlust, Torsion | je Saite ([S313](2026-12-27_S313_saiten.md)) | je Wert im Bericht; Verlust nach gemessenen Cellosaiten übertragen (BO7 a), Steife am Kontrabass aus Iowa (BO8 a) | Quelle, zum Teil übertragen |
| Verlust am Finger | 3,7 · 10⁻³ · Lage^0,52 | an gezupften Tönen von Iowa angepasst (BO17 a) | Rechnung |
| Reibung | Konstanten des Kontakts und des Haars | van Walstijn u. a. 2026 Tab. 1, an einer Cello-G-Saite gewählt, nicht gemessen (BO6 a) | Quelle |
| Weg der Stärke | v / β 0,8 (pp) … 7,0 m/s (ff), Abstand 1/7,5 … 1/19,5 der Länge | Violine nach Askenfelt 1988, sonst übertragen (BO18 a) | Rechnung |
| Bogenkraft über der kleinsten | 1,4 (pp) … 4 (ff) | an der Klangfarbe gewählt (BO22 a) | Rechnung |
| Größte Bogenkraft | 3 / 3,5 / 4 / 8 N | gesetzt; für Viola und Kontrabass ohne Quelle (BO24 a) | Annahme |
| Abstrahlung der Körper | je Band | an den Aufnahmen im ff berichtigt (BO14 a, BO25 a, BO25-1 a) | Rechnung |
| *Tasto*, *Ponticello* | 18,3 % und 2,45 % der Länge | sechs Cellisten, Zenodo 17207713, sonst übertragen (BO33 a, BO34 a); doppelte Kraft am Steg gesetzt | Messung, Kraft Annahme |
| Spiccato, Col legno, *Slide*, Zeit der Bindung | — | gesetzt, am Kern gewählt | Annahme |
| Tremolo | 12,5 Striche je Sekunde an der Violine | eine Sammlung ([S321](2026-12-28_S321_spielweisen_werte.md)); Kraft wie beim gewöhnlichen Strich (BO48 a) | Messung, Kraft Annahme |
| Vibrato | 5,5 Hz an der Violine | TinySOL, Median je Instrument 5,0 bis 5,8 Hz | Messung |
| Gruppe | Stimmung 10 Cent, Einsatz 40 ms | Mattheij 2010, Pätynen 2011 (BO37 a, BO38 a); acht Spieler gesetzt | Quelle |

Jeder Wert der Tafel trägt Quelle und Belegkraft in der `.lvinst` (QM1 a). Die Quellen der Körper stehen seit 36-10g im Register
`asset/loop/instrument_quellen.json` unter `bodies` und in `CREDITS.md`.

## Spielen

- **Stärke:** *Expression* führt durch Abstand, Geschwindigkeit und Kraft zugleich. Der Stimmer findet diesen Weg je Saite und Taste; ff ist die größte
  Stärke, die hält und anspricht (BO19 a, BO20 a). Der Weg gilt nur für den Körper, mit dem er gestimmt ist.
- **Stricharten:** *Arco*, *Spiccato*, *Tremolo*, *Col legno*, *Pizzicato* (BO26 a); gebunden *Legato* und *Slide* unter einem Strich.
- **Strich:** wechselt von selbst und ist setzbar. Ab- und Aufstrich klingen gleich (BO27 a).
- **Spuren:** *Expression*, *pitch*, *vibrato* laufend; *contact* (*Tasto*, *Ord.*, *Pont.*) und *mute* als Stufen.
- **Mehrere Töne:** solo zwei als Doppelgriff, drei und vier gebrochen (BO28 a); eine Gruppe teilt den Akkord unter sich auf.
- **Gruppe:** 1 bis 16 Spieler, jeder ganz gerechnet (BO36 a, BO40 a).

## Zielgrößen

| Zielgröße | Grenze | Violine | Viola | Cello | Kontrabass |
|---|---|---|---|---|---|
| Eine Gleitphase je Periode, jede Taste jeder Saite bei sechs Stärken | bekannte Ausnahmen in `werte/bow_known.txt` | hält | hält | hält | hält |
| Lautheit über den Umfang, Weg der App (LP3 a), solo / Gruppe | 15 LU | 8,0 / 9,8 | 6,9 / 6,0 | 12,8 / 10,3 | **18,5 / 18,8** |
| Dynamik pp nach ff, Median (BO3-1 a) | 14 bis 27 LU | 17,9 | 16,8 | 16,4 | **13,7** |
| Klangfarbe gegen die Sammlungen (BO3 a), Gruppen von 12 | echte Instrumente halten 93 % | 5 | 10 | 7 | 6 |
| Lautheit je Stärke über den Umfang (BO2 a) | alle 12 Reihen | zusammen 5 von 12 | | | |
| Rechenzeit einer Stimme mit Vibrato, Expression, Schwankung | 4,6 % der Echtzeit | an allen vier höchstens 3,9 % | | | |

Eine Gruppe zu acht kostet das Achtfache einer Stimme. Eine Minute Musik in vier Gruppen ist nach 13 s fertig gerechnet und beginnt nach unter 1 s
([S323](2026-12-29_S323_ensemble_hoerproben_ladezeit.md)). Das Stocken beim Abspielen kam nicht vom Kern, sondern von der Planung in der App; es ist seit
S323 behoben (längster Takt 1495 → 13 ms).

## Bekannte Abweichungen

Gemessen, nicht gehört.

**Mit Wert im Test**

- **Einzelne Töne gleiten nicht einmal je Periode:** 32 Einträge in `werte/bow_known.txt` (Solo und die zwei Violinen der Gruppe); die Töne von *Tasto* und
  Dämpfer in `werte/bow_known_ways.txt`.
- **Zwei gebundene Übergänge halten nicht:** Cello 50 → 48, Kontrabass 37 → 45, bei −2 dB ([S321](2026-12-28_S321_gebundene_noten.md) §3).

**Gemessen, ohne eigenen Wächter**

| Was | Zahl | Entscheid | Beleg |
|---|---|---|---|
| Kontrabass: Lautheit über den Umfang | 18,5 LU (solo), 18,8 LU (Gruppe) gegen 15 LU nach LP3 a | **offen (BO45)** | Konzept §6b, 36-10d |
| Kontrabass: Dynamik zu klein | 13,7 LU im Median, Ziel 14 bis 27 | bekannt (BO24 a) | [S319](2026-12-28_S319_abstrahlung_je_band.md) §7 |
| *Tremolo* am Cello F3 zu tief | −17,5 Cent in mf; die übrigen Töne im Median auf 1 bis 4 Cent | offen; der Ton liegt neben dem Wolfton, auch Pizzicato dort −9 Cent | [Tonhöhe des Tremolos](2026-12-29_S323_tremolo_tonhoehe.md) |
| *Tasto* und *Ponticello* an Viola F4 und Cello F3 kaum anders als *Arco* | *Ponticello* bei 2 bis 4 kHz −1,5 und +0,2 dB; im Median aller Töne des Cellos +6,5 dB, an Cellisten +10 dB | offen | [Hörliste](2026-12-29_S323_hoerliste_bogen.md) §2, [S321](2026-12-28_S321_tasto_ponticello.md) §3 |
| *Col legno* viel leiser als *Arco* | Violine 32, Viola 26, Cello 19 dB | offen, keine Quelle für den Pegel | Konzept §6b, 36-10e |
| *Spiccato* an Cello und Kontrabass leiser als das Ziel | −3,6 und −5,8 LU im ff | bekannt (BO35 a) | [S321](2026-12-28_S321_vier_spielweisen.md) |
| Klangfarbe | 28 von 48 Gruppen im Ziel; echte Instrumente 93 % | bekannt | [S319](2026-12-28_S319_abstrahlung_je_band.md) §7 |
| Leere Saiten klingen lange nach | C-Saite des Cellos über 30 s, −21 dB nach 10 s | bekannt (BO17 a) | [S317](2026-12-28_S317_abklingen_finger.md) |
| Kein Bogengeräusch | 8 bis 16 kHz 8 bis 17 dB unter den Aufnahmen | nicht gebaut | [S319](2026-12-28_S319_kern_bowedstring.md) §4 |

## Loops und Hörlisten

- Beispiele unter `asset/loop/modelled_instruments/`: `bowed_strings_demo` (vier Takte solo, vier Takte Gruppen), je Instrument ein Loop mit zwölf Spielweisen.
- Ganzes Stück unter `full/`: Mozart, *Eine kleine Nachtmusik* KV 525, vier Sätze (`mozart_kv525_1_demo` bis `_4_demo`) für vier Gruppen, ♩ = 144 / 80 / 132 / 176
  (BO49 a bis BO52 a). Dazu lokal je eine Fassung mit Kontrabässen (BO51 a).
- Hörlisten, alle **ungehört**: `bogen_36` (115 Klänge, 88 Punkte, davon 27 Paare gegen Aufnahmen), `ensemble_36` (34 Klänge, 30 Punkte), der Kontrabass als
  `bogen_36_kontrabass` nur am Hörort. `bogen_36` löst IC `03_bogen_saite` ab (LG1 a).

## Prüfung

- **Bezug:** `werte/bow_path.json` (der gestimmte Weg je Körper), `werte/bow_core.txt` (Abdrücke), `werte/bow_known.txt`, `werte/bow_known_ways.txt`. Ändern sich die Moden am
  Steg eines Körpers, in dieser Reihenfolge neu: Weg (`LUMIVIZ_BOW_PATH_WRITE=all`), Abdrücke (`LUMIVIZ_BOW_FINGERPRINT_WRITE=1`), bekannte Töne
  (`LUMIVIZ_BOW_KNOWN_WRITE=1`), die `.lvinst` (`LUMIVIZ_BOW_INSTRUMENTS_WRITE=1`), Loop-Werte, Klangfassung. Ändert sich nur die Abstrahlung, bleibt der Weg gleich.
- **Tests:** `test_InstrumentModelsBowedString` (Unit), `test_InstrumentModelsBow` (Referenz), `test_LoopBow`, `test_LoopBowSection`, `test_LoopBowListening` (Integration);
  enger Satz `*36-*` in allen drei Programmen.
- **Messfälle:** `LUMIVIZ_36_7_MEASUREMENT` (Zielgrößen, WAV je Taste), `LUMIVIZ_36_4_TIME`, `LUMIVIZ_36_7_TIME`, `LUMIVIZ_36_9_TIME` (Rechenzeit), `LUMIVIZ_36_8C_MEASUREMENT`
  (*Tasto*, *Ponticello*, Dämpfer), `LUMIVIZ_36_9E_PIECE` (Ladezeit), `LUMIVIZ_TICK_MEASUREMENT` (Stocken in der App).
- **Kontrabass:** nur mit `LUMIVIZ_EXTRA_BODIES=<ordner>` und `LUMIVIZ_LOCAL_INSTRUMENTS=1`; ohne sie lassen die Tests ihn aus und sagen es.

## Offen

1. **Hören:** die drei Hörlisten und KV 525. Daran hängen Kipppunkte von BO21 a, BO25 a, BO28 a, BO34 a bis BO39 a, BO48 a, BO49 a, BO51 a und BO52 a.
2. **Lizenz der Kontrabass-Daten** (Anfrage an Mark Rau); bis dahin bleibt er lokal.
3. **BO45:** welche Grenze der Lautheit über den Umfang für den Kontrabass gilt.
4. **Keine Messung gefunden** für: Kraftgrenze an Viola und Kontrabass, Pegel von *Col legno*, Kraft bei *Ponticello*, Dauer der Brechung eines Akkords.

## Eigene Berichte und Recherchen

- [2026-12-28_S319_abstrahlung_je_band.md](2026-12-28_S319_abstrahlung_je_band.md) — warum die Körper am Kern falsch klingen (36-7): Abstrahlung aus
  Aufnahme minus gerechneter Stegkraft, drei Ursachen, Fassungen gegen Klangfarbe und Lautheit; Entscheid BO25 a, gebaut in S320 (§7).
- [recherche/2026-12-29_S322_streuung_streichergruppe.md](recherche/2026-12-29_S322_streuung_streichergruppe.md) — Streuung von Einsatz, Tonhöhe und Vibrato in einer Gruppe (36-9)
- [recherche/2026-12-29_S323_kv525_ausgaben.md](recherche/2026-12-29_S323_kv525_ausgaben.md) — KV 525: Ausgaben mit Rechten, Umfang je Satz, Prüfung der vier Sätze (36-11, BO49 a bis BO51 a)
- [2026-12-29_S323_tremolo_tonhoehe.md](2026-12-29_S323_tremolo_tonhoehe.md) — warum das Tremolo zu tief klingt: Ursache mit Gegenproben, 113 Aufnahmen, fünf Fassungen, gebaut nach BO48 a
- [2026-12-29_S323_hoerliste_bogen.md](2026-12-29_S323_hoerliste_bogen.md) — Hörliste `bogen_36` (36-10f): Inhalt, Aufnahmen und Lizenzen, zwei Befunde (Tremolo zu tief, *Tasto* / *Ponticello*)
- [2026-12-29_S323_ensemble_hoerproben_ladezeit.md](2026-12-29_S323_ensemble_hoerproben_ladezeit.md) — Ladezeit eines Stücks mit Ensemble, vier gegen acht Stimmen am Signal, Hörliste `ensemble_36` (36-9e)
- [2026-12-29_S322_rechenzeit_acht_stimmen.md](2026-12-29_S322_rechenzeit_acht_stimmen.md) — Rechenzeit einer Stimme gegen acht (36-9, Haltepunkt)
- [2026-12-28_S321_vier_spielweisen.md](2026-12-28_S321_vier_spielweisen.md) — Pizzicato, Spiccato, Tremolo und Col legno im Kern (36-8d), Pegel zueinander
- [2026-12-28_S321_tasto_ponticello.md](2026-12-28_S321_tasto_ponticello.md) — Abstand und Klang von *Tasto* und *Ponticello* an sechs Cellisten und am Kern (36-8c, BO33 a, BO34 a)
- [2026-12-28_S321_gebundene_noten.md](2026-12-28_S321_gebundene_noten.md) — gebundene Noten im Kern `bowedString` (36-8b): *Legato* und *Slide* unter einem Strich, Messung der Übergänge
- [2026-12-28_S321_spielweisen_werte.md](2026-12-28_S321_spielweisen_werte.md) — Zahlen der Spielweisen (36-8a), BO29 a bis BO32 a
- [2026-12-28_S319_kern_bowedstring.md](2026-12-28_S319_kern_bowedstring.md) — der Kern `bowedString` (36-7): was gebaut ist, Wächter, Raten,
  Rechenzeit, die Zielgrößen aus 36-2 am Kern, vier Fassungen für die Klangfarbe über der Stärke; Entscheide BO22 a bis BO24 a; Recherche dazu [bs24](recherche/2026-12-28_S319_bogenkraft_werkbank_bs24.md).
- [2026-12-28_S319_ansatz_bogenwechsel.md](2026-12-28_S319_ansatz_bogenwechsel.md) — Ansatz und Bogenwechsel (36-6): das Modell gegen die
  gemessenen Ansätze von Lampis u. a., Beschleunigung je Taste, größte Stärke, die anspricht, Umkehr des Bogens; Entscheide BO19 a, BO20 a, BO21 a.
- [2026-12-28_S318_weg_der_staerke.md](2026-12-28_S318_weg_der_staerke.md) — der Weg der Stärke (36-6): Abstand, Geschwindigkeit und Kraft
  je Stärke; Entscheid BO18 a.
- [2026-12-28_S317_abklingen_finger.md](2026-12-28_S317_abklingen_finger.md) — warum gezupfte Töne zu lange klingen (BO7 a): der Verlust am Finger,
  gegen Iowa, Percival und den gestrichenen Ton gerechnet; Entscheid BO17 a, gebaut.
- [2026-12-28_S317_koerper_kontrabass.md](2026-12-28_S317_koerper_kontrabass.md) — Körper des Kontrabasses (36-5): Rohdaten von Rau u. a. 2023 und
  Guettler u. a. 2008 (Achse geklärt), Abstrahlung, Wolfton; gebaut nach BO16 a, wegen der Lizenz nicht im Repo.
- [2026-12-28_S317_koerper_viola.md](2026-12-28_S317_koerper_viola.md) — Körper der Viola (36-5): Stegadmittanz aus Maestre u. a. 2013 mit geklärtem Bezug, Abstrahlung nach Iowa; Entscheid BO15 a und der gebaute Körper.
- [2026-12-28_S317_abstrahlung_cello.md](2026-12-28_S317_abstrahlung_cello.md) — Abstrahlung des Cellos je Band (36-5), gemessen an
  TU Berlin, Iowa und TinySOL, die runde Ecke der Saite abgetrennt; Entscheid BO14 a und der gebaute Körper; Violine über 4 kHz (Programme unter `proben/2026-12-28_S317_*`).
- [2026-12-27_S316_koerper_cello.md](2026-12-27_S316_koerper_cello.md) — Körper des Cellos (36-5): vier Angaben zur Wolfmode, der
  Wolfton am Baustein, Abklingen und Leistung je Option; Entscheid BO13 a (Programme unter `proben/2026-12-27_S316_*`).
- [2026-12-27_S315_koerper_violine.md](2026-12-27_S315_koerper_violine.md) — Körper der drei Violinen (36-5): Modalfit an CNSM und Abstrahlung;
  Entscheide BO11 a und BO12 a (Programme unter `proben/2026-12-27_S315_*`).
- [2026-12-27_S314_bauart_schleife.md](2026-12-27_S314_bauart_schleife.md) — Bauart der gestrichenen Saite (36-4): Umlauf-Filter
  gegen Moden, Platz für den Bogen, Kopplung an den Körper, Rechenzeit; Entscheid BO10 a, der gebaute Baustein.
- [2026-12-27_S313_saiten.md](2026-12-27_S313_saiten.md) — Werte der 16 Saiten (36-4): Zug, Masse, Steife, Verlust, Torsion mit
  Quelle, Umlauf-Filter aller 16 Saiten; Umfang je Saite; Entscheide BO7 a, BO8 a, BO9 a (Programme unter
  `proben/2026-12-27_S313_*` und `…_S314_*`).
- [2026-12-26_S312_pruefstand_reibung.md](2026-12-26_S312_pruefstand_reibung.md) — Prüfstand der gestrichenen Saite (36-3): Saite
  gegen die Formel, Abb. 3b und 3c aus Galluzzo u. a. 2017 nachgestellt, drei Reibgesetze gegen Messungen; Entscheid BO6 a
  (Programm, Auswertung und Ausgaben unter `proben/2026-12-26_S312_*`).
- [2026-12-26_S311_befund_gleitphasen.md](2026-12-26_S311_befund_gleitphasen.md) — wie oft die Saite der Vorlage gleitet, welche
  Kraft sie braucht (Programm und Rohausgaben unter `proben/`).
- [2026-12-26_S311_zielgroessen.md](2026-12-26_S311_zielgroessen.md) — Lautheit, Klangfarbe, Ansatz, Schwankung und Pizzicato aus
  den Aufnahmen Iowa, TinySOL, TU-Note; Schwellen der Klasse (Programm, Auswertung und Tabellen unter `proben/`).
- [2026-12-14_S274_bestandsaufnahme.md](2026-12-14_S274_bestandsaufnahme.md) — Bestand vor dem Teilplan.
- `recherche/` — die Werkbank-Berichte bs01 (Quellen), bs11 (Grundlagen), bs21 (Reibung), bs22 (Körper und Saiten der
  tiefen Instrumente) und bs23 (Bogenführung, Spielweisen); was gegengelesen ist, steht im Kopf je Bericht.

## Aus InstrumentsCalculation

- [ic/](ic/README.md) — die Vorarbeiten aus IC unverändert (Modellentwurf, Modell, Messplan, offene Fragen, Recherchen); Wortlaut wie in IC, nur die Links gerichtet.
- Rechenkern und Stimmwerkzeug als Vorlage (`klassen/03_bogen_saite`, `werkzeuge/stimme_bogen.cpp`, `gemeinsam/Reibung`): nicht übernommen (BO1 a), **seit S323 archiviert** unter
  `E:\archive\LumiViz\entfernt\S323_36-12_harvest_klasse3` (mit `SHA256SUMS`), im Git-Verlauf zuletzt im Commit `5a5fa21b`. Für die Probe
  `2026-12-26_S311_gleitphasen` und die Messung der fünf Vorlagen (`../anbindung-ic/proben/2026-12-26_S311_*`) von dort holen.
- Hörliste aus IC: seit S323 abgelöst durch `bogen_36` — die Kopie unter `hoertest/listen/ic/03_bogen_saite/` ist entfernt, Liste und Klänge liegen mit `abgeloest.txt` im Archiv
  `E:\archive\LumiViz\hoerproben\IC\03_bogen_saite\`.
- Fremde Arbeiten: `…\cmake\quellen\bogen-saite\` (Index [`../../archiv/Index_quellen.md`](../../archiv/Index_quellen.md)).
