# Bogen-Saite (Klasse 3)

> **Seit:** S182 (2026-11-09), Auflösung von InstrumentsCalculation (AU1 a).  
> **Stand (S323):** Stufe 36, Teilplan in `../../audio/Instrumente_IC_Konzept.md` §6b. Gebaut sind der Kern `bowedString`, die Spielweisen in
> der App, das Ensemble und die Instrumente `violin`, `viola`, `cello`, `violin_section`, `viola_section`, `cello_section` mit Loops und Hörlisten
> (36-1 bis 36-10). `double_bass` und `double_bass_section` liegen nur lokal (BO16 a). In Arbeit: ganze Stücke (36-11, KV 525: alle vier Sätze gebaut, nicht gehört). Offen: Bericht der Klasse und Abschluss (36-12).

## Bekannte Abweichungen (Stand 36-10)

Gemessen, nicht gehört.

| Was | Zahl | Entscheid | Beleg |
|---|---|---|---|
| *Tremolo* am Cello F3 zu tief | −17,5 Cent in mf (vor BO48 a −37); die übrigen Töne im Median auf 1 bis 4 Cent | offen; Ton neben dem Wolfton, auch Pizzicato dort −9 Cent | [Tonhöhe des Tremolos](2026-12-29_S323_tremolo_tonhoehe.md) |
| *Tasto* und *Ponticello* an Viola F4 und Cello F3 kaum anders als *Arco* | *Ponticello* bei 2 bis 4 kHz −1,5 und +0,2 dB gegen den gewöhnlichen Strich; im Median aller Töne des Cellos +6,5 dB, an Cellisten +10 dB | offen | [Hörliste](2026-12-29_S323_hoerliste_bogen.md) §2, [S321](2026-12-28_S321_tasto_ponticello.md) §3 |
| *Col legno* viel leiser als *Arco* | Violine 32, Viola 26, Cello 19 dB | offen, keine Quelle für den Pegel | Konzept §6b, 36-10e |
| Leere Saiten klingen lange nach | C-Saite des Cellos über 30 s, −21 dB nach 10 s | bekannt (BO17 a) | [S317](2026-12-28_S317_abklingen_finger.md) |
| *Spiccato* an Cello und Kontrabass leiser als das Ziel | die größte Bogenkraft begrenzt | bekannt (BO35 a) | [S321](2026-12-28_S321_vier_spielweisen.md) |
| Kontrabass: Dynamik zu klein | 13,2 LU im Median | bekannt (BO24 a) | [S319](2026-12-28_S319_kern_bowedstring.md) §5 |
| Kontrabass: Lautheit über den Umfang | 18,5 LU (solo), 18,8 LU (Ensemble) gegen 15 LU nach LP3 a | **offen (BO45)** | Konzept §6b, 36-10d |
| Einzelne Töne gleiten nicht einmal je Periode | 32 Einträge | bekannt | `werte/bow_known.txt` |
| Zwei gebundene Übergänge halten nicht | Cello 50 → 48, Kontrabass 37 → 45, bei −2 dB | bekannt | [S321](2026-12-28_S321_gebundene_noten.md) §3 |

## Aus LumiViz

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

- [ic/](ic/README.md) — die Vorarbeiten aus IC unverändert (Modellentwurf, Modell, Messplan, offene Fragen,
  Recherchen); Wortlaut wie in IC, nur die Links gerichtet.
- Rechenkern als Vorlage: `harvest/instruments-calculation/rechnung/klassen/``03_bogen_saite/` (nicht gebaut, nach U5).
- Hörliste aus IC: `hoertest/listen/ic/03_bogen_saite/` (nach U6), Klänge unter `…\cmake\hoerproben\IC\`.
- Fremde Arbeiten: `…\cmake\quellen\bogen-saite\` (Index `../../archiv/Index_quellen.md`).
