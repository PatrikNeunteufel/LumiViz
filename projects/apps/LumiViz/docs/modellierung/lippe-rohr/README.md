# Lippe und Rohr (Klasse 7) — der Kern `lipReed`

> **Seit:** S182 (2026-11-09), Auflösung von InstrumentsCalculation (AU1 a); gebaut S247–S298, Stufe 34m.  
> **Zweck:** was LumiViz von der Klasse 7 rechnet, woher die Werte kommen, wie es geprüft ist, was es kostet und was offen ist.  
> **Entscheide:** [`audio/Instrumente_IC_Konzept.md`](../../audio/Instrumente_IC_Konzept.md) §6 (Teilplan 34m, LR1 a bis RZ9 a); die
> Übernahme je Baustein im [Übernahme-Journal](../anbindung-ic/Uebernahme_Journal.md) §6g (J91–J93, J95–J104).  
> **Stand:** 2026-12-20 (S298) — Rechenfassung 4; Stufe 34m erledigt, voller Lauf mit `LUMIVIZ_WHOLE_PIECES=1` 2145 / 2145 unter Release-clang und Testing-MSVC (MSVC: „Loop Panel 29d“ im Lauf rot, zeitabhängig seit S276, allein grün)

## Was LumiViz rechnet

Ein Kern für alle drei Instrumente: die Lippe als Ventil am Mundstück, angeregt vom Blasdruck über die ganze Note, gekoppelt an die
vermessene Bohrung. Die Lippe hat zwei Schwingungen (Cullen u. a. 2000); Posaune und Trompete laufen als Wellenschleife mit einem
Zylinder, dessen Wellenfront sich bei großem Druck aufsteilt (Schmettern), das Alphorn als Summe seiner Pole, weil es keinen Zylinder
hat. Ein Satz Lippenwerte gilt für alle drei. Die Herleitung steht in den Berichten unten, die Formeln im Kopf von
`InstrumentModels/brass/Brass.hpp`.

| Datei | Bohrung | Umfang | Besonderes | Pegel der Datei |
|---|---|---|---|---|
| `trombone` | Conn 88H mit Mundstück (Braden 2006, LR7 a) | Tasten 34, 41–74 (LR17 a) | Zug; Dämpfer *Straight*, *Cup*, *Harmon* und *Wah* | 0,4261 |
| `trumpet` | Smith-Watkins in B♭ (Harrison-Harsley 2018, LR18 a, LR22 a), Stimmzug 21 mm (LF2 a) | Tasten 54–82 | drei Ventile mit Standardgriffen | 0,707 |
| `alphorn` | Fis, 3,400 m (Marcinnò u. a. 2026; Napf nach Schneider 1995, LR11-2 a, LF2 a) | nur die Naturtöne 2–18: 17 Tasten von 42 bis 80 (LR4 a, BF2 a) | die übrigen Tasten sind stumm und in Creator und Editor gekennzeichnet (NT1 a) | 0,5851 |

Alle drei sind **ungemessen** (Z2 a): die Bohrungen und Lippenwerte haben Quellen, aber kein Ton ist gegen dasselbe Instrument gestimmt.
Tuba, Horn und Didgeridoo kommen erst mit belegter Bohrung bzw. Lippe (LR1 a).

## Werte und ihre Herkunft

| Größe | Wert | Quelle | Belegkraft |
|---|---|---|---|
| Masse und Ruhespalt der Lippe | 16,7 kg/m², 0,49 mm bei 210 Hz | Cullen u. a. 2000 Tab. B (LW1 a) | Quelle (künstliche Lippen) |
| ihr Gang über der Lippenfrequenz | ∝ f^(−0,6) | an Gilbert u. a. 2018 und Doc u. a. 2023 gerechnet | Rechnung |
| Güte, zweite Schwingung | 9,5; a₂ höchstens 1,1; f₂/f₁ 1,18; Q₂ 11,4 | Cullen u. a. 2000 Tab. B | Quelle |
| Gesetz für a₂ | 155 Hz, Exponent 2, Rundung 3 | angepasst (NG1 a) | Rechnung |
| Blasdruck | Schwelle des Modells mal 1,25 (pp) … 3,4 (ff), höchstens 25 kPa | LR14 a, BF1 a, BF2 a; Deckel Fletcher & Tarnopolsky 1999 | Modell, Deckel Quelle |
| Luft in der Bohrung | trocken 26,85 °C | Harrison-Harsley 2018 Tab. 2.4, Boutin u. a. 2013 (LF1 a) | Quelle |
| Schwankung und Atemgeräusch | je Instrument und Stärke | an Aufnahmen der TU Berlin und Iowa MIS gestimmt (AT1-1 a, AT2-3 a) | Messung |
| Streuung der Intonation | je Teilton | Bertsch 1998 (ST1-1 a, ST1-2 a) | Quelle (Trompete), sonst übertragen |
| gebundene Töne | *Soft tongue* 50 % über 60 ms, Stoß am laufenden Zug 30 %, Ventile 10 ms, Hand 13 m/s² | BH1 a, BH4 a; Hand Ekdahl 2001, Kemp u. a. 2015 | Tiefen und Ventilzeit Annahme, Hand Quelle |

Jeder Wert der Tafel trägt Quelle und Belegkraft in der `.lvinst` (QM1 a), Schlüssel in `asset/loop/instrument_quellen.json`.

## Spielen

- **Stärke:** je Taste gestimmt, bei welcher Stärke der Ton 2 … 20 dB leiser klingt; unter der Dynamik der Taste bleibt der Rest Pegel
  (BD1 a–BD3 a). *Expression* und *breath* wirken auf dieser Stufe in dB (XB1 a), *breath* über 1 schiebt bis höchstens ff (SB1-1 a).
- **Linien:** *breath*, *lip* (Cent der Lippe, nicht des Tons; der Ton folgt nur zum Teil, LL1 a), *pitch*, *vibrato*, an der Posaune *mute* und *wah*.
- **Artikulationen:** *Fall*, *Doit*, *Growl* (BW1 a, BW2 a); gebunden *Legato*, *Soft tongue*, *Slide* (BH1 a–BH3 a), im Editor und als *Bound notes* im Creator
  stellbar (XB2 a).
- **Atem:** Atemzeichen mit Dauer und Menge, Lunge mit gemessenem Fluss, *Breathe from notes* (AZ1 a, LV1 a, FG1 a, EA1 a); *Spread* streut die Intonation je
  Vorkommen.

## Zielgrößen

| Zielgröße | Grenze | Posaune | Trompete | Alphorn |
|---|---|---|---|---|
| jede Taste spricht an, Ton ±10 Cent, pp < mf < ff (Wächter 34m-7e) | alle | 35 von 35 | 29 von 29 | 17 von 17; am 18. Naturton mf = ff (Deckel) |
| Lautheit über den Umfang, Weg der App (LP3 a) | 22 LU (LR21 a) | 17,6 LU | 12,2 LU | 15,9 LU |
| Schwelle gegen die Messung | nahe 1 | B♭2 beim 0,99-Fachen von Gilbert u. a. 2018 | B♭3 beim 1,32-Fachen von Doc u. a. 2023 | keine Messung |
| Pegel der Teiltöne gegen die lineare Analyse (LL2 a) | 1,4 dB, Alphorn 0,6 dB | 0,75 dB | 1,20 dB | hält |
| Dauerton periodisch, neben den Teiltönen (Wächter 34m-K1) | −40 dB | hält | hält | drei Fälle, siehe unten |
| Bindung: kein falscher Ton, kein Abriss (87 Paare, drei Stärken) | — | hält | hält | hält, außer *Slide* in die Tiefe |
| Rechenzeit, gehaltener Ton | 4,6 % der Echtzeit | 3,3–3,4 % | 3,4–3,8 % | 1,7–2,4 % |

Die Grenze über den Umfang stand im Teilplan auf 15 LU; LR21 a hat sie für die Klasse auf 22 LU gesetzt. Rechenzeit unter Release-clang, ein Thread (S295, S297).

## Bekannte Abweichungen

**Mit Wert im Test**

- Neben den Teiltönen über −40 dB: Alphorn 61 im pp −39,1 dB, 74 und 76 im ff −37,5 dB (`werte/blech_periodisch.txt`).
- Alphorn, 18. Naturton (Taste 80): mf und ff am selben Deckel von 25 kPa, also gleich laut.
- *Slide* am Alphorn hinab unter den 6. Naturton reißt ab; auf dem 2. steht der Ton auch nach 2,5 s noch nicht (BH3 a).
- 6 von 192 leisen Ventilpaaren der Trompete brechen 65–95 ms lang um mehr als 6 dB ein (BH4 a).
- Posaune mit laufendem Zug 4,9–5,1 % der Echtzeit (RZ9 a).

**Gemessen, ohne eigenen Wächter**

- Dämpfer der Posaune: einzelne Töne sprechen nicht an (*Straight* B♭4 und *Cup* B♭3 im pp, *Harmon* F3 im pp und mf). Gestimmt wird ohne Dämpfer.
- Das Atemgeräusch liegt bis 5 dB unter den Aufnahmen (Grenze 8 dB).
- *Soft tongue* an der Trompete bricht unter rund 100 ms je Ton ein; ein Triller gelingt an der Posaune nicht als Kette.
- Bindungen abwärts sind schneller als gemessen (Logie 2012, BH2 a).
- Alphorn, Naturtöne 14–16: der Ton liegt am unteren Rand des Bereichs, 25–50 Cent der Lippe trennen ihn vom nächsten Naturton.
- Streuung der Intonation: 48 von 62 Proben im 0,8- bis 1,25-Fachen des Ziels; Ausreißer Alphorn 79 und 80.

## Loops und Hörlisten

- Beispiele unter `asset/loop/modelled_instruments/`: `brass_demo`, `alphorn_demo`, `alphorn_breath_demo`, je Instrument ein Loop der Nuancen.
- Ganze Stücke unter `full/`: Arban *Fantaisie brillante* (Trompete, Klavier), Guilmant *Morceau symphonique* (Posaune, Klavier), Kühreihen der Appenzeller (Alphorn,
  Gitarre, Klavier) — mit Atem und Bindebögen. Reihenfolge der Schreiber: `make_whole_pieces.py`, dann `LUMIVIZ_BRASS_WHOLE_BREATH_WRITE=1`.
- Hörlisten, alle **ungehört**: `blech_34m` (63 Klänge, 57 Punkte), `alphorn_lippe_34m10g` (16 Paare alte gegen neue Lippe), `boegen_34m10h5` (15 Paare gebunden gegen
  gestoßen). `blech_34m` löst IC `07_lippe_rohr` ab (LG1 a).

## Prüfung

- **Bezug:** `werte/blech_ic.txt`, seit Rechenfassung 2 vom Kern geschrieben (`LUMIVIZ_BRASS_REFERENCE_WRITE=1`, rund 5 min; LR28 a), dazu `blech_periodisch.txt` und
  `blech_atem.txt`. Nach einer Änderung an Kern, `gemeinsam/` der Klasse 7 oder Stimmer in dieser Reihenfolge: Bezug, `InstrumentTuneTool` je Datei, Loop-Werte, Klangfassung.
- **Tests:** `test_InstrumentModelsBlech`, `…BlechBausteine`, `…BlechBindung`, `test_InstrumentMeasureAnblasschwelle`, `test_LoopBlech`; enger Satz
  `*34m-*,*Loop Blech*,*Anblasschwelle*`.
- **Messfälle:** `LUMIVIZ_34M_MEASUREMENT` (Zielgrößen), `LUMIVIZ_34M7C_TIME` (Rechenzeit), `LUMIVIZ_34M10G_MEASUREMENT` (Reichweite der Lippe), `LUMIVIZ_34M10G2C_MEASUREMENT`
  (Blasdruck, Fluss), `LUMIVIZ_34M10H_MEASUREMENT` (Bindung), `LUMIVIZ_FLIPS_MEASUREMENT` (Töne, die in Stücken kippen), `LUMIVIZ_LUNG_MEASUREMENT`, `LUMIVIZ_SPREAD_MEASUREMENT`.

## Offen

1. **Hören:** die drei Hörlisten; an ihnen hängen Kipppunkte von BH1 a, BH4 a, KH7 a und LL2 a.
2. **Alphorn klingt noch synthetisch** (Urteil eines Alphornspielers, S285, Rechenfassung 3): sieben Punkte, zuerst eine Aufnahme als Bezug
   ([Offene Punkte](../../Offene_Punkte.md) §7).
3. **Dämpfer** stimmen; die Werte der Dämpfer stammen aus IC und sind Annahmen.
4. **Keine Messung gefunden** für: Schwelle und Lippe am Alphorn, Laufzeit eines Ventils, Tiefe des weichen Zungenstoßes.

## Eigene Berichte

- [2026-12-06_S245_befund_ic_vorlage.md](2026-12-06_S245_befund_ic_vorlage.md), [2026-12-06_S246_gegenproben_vor_teilplan.md](2026-12-06_S246_gegenproben_vor_teilplan.md)
  — die IC-Vorlage am Ton gemessen, vor dem Teilplan: Alphorn fast stumm, 45 / 29 LU über den Umfang, Filter der Schleife zu kurz, Lippe siebenmal zu leicht.
- [2026-12-07_S248_pruefstand_anblasschwelle.md](2026-12-07_S248_pruefstand_anblasschwelle.md) — Prüfstand Anblasschwelle, Kern gegen Analyse (34m-4).
- [2026-12-07_S250_herleitung.md](2026-12-07_S250_herleitung.md) — Herleitung der Rechenfassung 2 (34m-6): Bohrungen, Mundstück, Schmettern, Blasdruck, Umfang, Abstrahlung,
  Resonator des Alphorns. Die Lippenwerte darin sind durch LW1 a abgelöst.
- [2026-12-13_S271_herleitung_tonbeginn.md](2026-12-13_S271_herleitung_tonbeginn.md) — der Tonbeginn mit offener Lippe (LR16 a).
- [2026-12-14_S273_herleitung_alphorn.md](2026-12-14_S273_herleitung_alphorn.md) — das Alphorn: Pole, Ausgang, tiefe Naturtöne.
- [2026-12-14_S275_herleitung_ff_periodisch.md](2026-12-14_S275_herleitung_ff_periodisch.md) — warum das ff nicht periodisch war (K1), die Laufstrecke als Hülle (SS1 a).
- [2026-12-14_S275_kuehreihen_naturtoene.md](2026-12-14_S275_kuehreihen_naturtoene.md) — welche Kühreihen auf den Naturtönen liegen.
- Lippe mit zwei Schwingungen (34m-10g): [S286 Biegung](2026-12-18_S286_herleitung_lippe_biegung.md), [S287 Luft](2026-12-18_S287_herleitung_luft_resonanzen.md),
  [S288 Lippenwerte](2026-12-18_S288_herleitung_lippenwerte.md), [S290 Blasdruck](2026-12-18_S290_herleitung_blasdruck.md),
  [S291 Fluss](2026-12-18_S291_herleitung_fluss_lippe.md), [S292 Stimmer](2026-12-19_S292_herleitung_stimmer.md),
  [S293 Rechenfassung 4](2026-12-20_S293_rechenfassung4.md).
- [2026-12-20_S294_herleitung_bindung.md](2026-12-20_S294_herleitung_bindung.md) — gebundene Töne (34m-10h).
- Protokolle und Programme unter [proben/](proben), zuletzt [Schwankung und Atemgeräusch](proben/2026-12-16_S279_at1_at2_messung.md),
  [Bindung am Kern](proben/2026-12-20_S295_bindung_kern.md), [Expression](proben/2026-12-20_S296_expression_messung.md),
  [Bindebögen und Ventile](proben/2026-12-20_S297_boegen_messung.md).

## Recherchen

Unter [recherche/](recherche), Berichte der Werkbank und der Agenten unverändert mit Kopf. Tragend sind:

- [Lippe, Blasdruck, Schwelle](recherche/2026-12-07_S249_quellen_lippe_druck_schwelle.md) und der [Werkbank-Bericht dazu](recherche/2026-12-07_S249_blech_lippe_druck_werkbank.md)
- [Geometrie](recherche/2026-11-16_S201_alphorn_geometrie_werkbank.md) und [Nacharbeit](recherche/2026-11-17_S203_alphorn_nacharbeit_werkbank.md) zum Alphorn
- [Tonbeginn](recherche/2026-12-07_S271_blech_tonbeginn_werkbank.md), [tiefe Naturtöne](recherche/2026-12-07_S273_alphorn_tiefe_naturtoene_werkbank.md)
- [Fluss, Lungenvolumen, Atemstellen](recherche/2026-12-17_S281_blech_fluss_volumen_atemstellen.md)
- [Zug, Zunge, Ventil](recherche/2026-12-20_S294_bindung_zug_zunge_ventil_agent.md)
- [Ganze Stücke](recherche/2026-12-14_S274_ganze_stuecke_blech.md); für Horn und Tuba (nicht gebaut) die vier Berichte `…_waldhorn_tuba_…`

## Aus InstrumentsCalculation

- [ic/](ic/README.md) — die Vorarbeiten aus IC unverändert (Modellentwurf, Modell, Messplan, offene Fragen, Recherchen); Wortlaut wie in IC, nur die Links gerichtet.
- Rechenkern und Stimmwerkzeug als Vorlage (`klassen/07_lippe_rohr`, `werkzeuge/stimme_blech.cpp`): **seit S298 archiviert** unter
  `E:\archive\LumiViz\entfernt\S298_34m-11_harvest_klasse7` (mit `SHA256SUMS`), im Git-Verlauf zuletzt im Commit `bd29255e`. Für `abdruck_blech.bat`,
  `abdruck_blech_stimme.bat` und die Proben S245 / S246 / S250 von dort holen.
- Hörliste aus IC: seit S299 (34l-3) abgelöst durch `blech_34m` — die Kopie unter `hoertest/listen/ic/07_lippe_rohr/` ist entfernt, Liste und Klänge liegen mit `abgeloest.txt` im Archiv `E:\archive\LumiViz\hoerproben\IC\07_lippe_rohr\`.
- Fremde Arbeiten: `…\cmake\quellen\lippe-rohr\` (Index [`../../archiv/Index_quellen.md`](../../archiv/Index_quellen.md)).
