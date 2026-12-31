# Rohrblatt und Rohr (Klasse 8) — der Kern `reedPipe`

> **Seit:** S182 (2026-11-09), Auflösung von InstrumentsCalculation (AU1 a); gebaut S324–S326, Stufe 37.
> **Zweck:** was LumiViz von der Klasse 8 rechnet, woher die Werte kommen, wie es geprüft ist, was es kostet und was offen ist.
> **Entscheide:** [`audio/Instrumente_IC_Konzept.md`](../../audio/Instrumente_IC_Konzept.md) §6b (Teilplan 37, RO1 a bis RO33 a); Abschluss im
> [Übernahme-Journal](../anbindung-ic/Uebernahme_Journal.md) §6i (J108).
> **Stand:** 2026-12-31 (S326) — Stufe 37 erledigt, nicht gehört; Lauf am Stufenende unter Release-clang ohne ganze Stücke: 2403 Fälle (Unit 1176, Integration 794, Referenz 433), 2401 im Lauf grün, die zwei roten danach grün (Bezug der sechs Dateien berichtigt; „Retune on the harp“ allein gefahren); Testing-MSVC die betroffenen Fälle: Unit 1176 / 1176, Loop-Fälle der Integration 479 / 480, Referenz `*37-*` 15 / 15 und `*34m-*` 67 / 67; dort bleibt „Retune on the harp“ an seiner Zeitgrenze rot (allein 3,5 s statt 2 s, bekannt seit S309)

## Was LumiViz rechnet

Ein Kern für Einzel- und Doppelrohrblatt. Das Blatt liegt unter der Lippe und schwingt am Rohr; das Rohr ist die belegte Bohrung mit ihren Tonlöchern, je Griff einmal gerechnet (RO13 a). Wo ein
Registerloch offen ist, ist das Rohr dort geteilt und verliert Schall durch den Strahl (RO15 a). Gerechnet wird bei 96 kHz (RO20 a). Aus der Vorlage von InstrumentsCalculation ist nichts übernommen: Sie
kannte weder Löcher noch Griffe, Oboe und Fagott spielten nicht (RO4 a).

| Datei | Bohrung | Umfang | Pegel der Datei |
|---|---|---|---|
| `clarinet` | nach Debut u. a. 2005 | D3–C6 | 0,686 |
| `soprano_saxophone` | gerader Kegel nach Chen u. a. 2009 | G♯3–D♯6 | 0,5117 |
| `alto_saxophone` | gerader Kegel nach Petersen u. a. 2020 | C♯3–G♯5 | 0,6202 |
| `tenor_saxophone` | gerader Kegel nach Chen u. a. 2009 | G♯2–D♯5 | 0,6263 |
| `oboe` | nach Nederveen & de Bruijn 1967 | A♯3–C6 | 0,4540 |
| `bassoon` | Heckel nach Rachor | A♯1–F4 | 0,9539 |

## Werte und ihre Herkunft

| Größe | Quelle | Belegkraft |
|---|---|---|
| Bohrung und Löcher von Klarinette, Oboe, Fagott | die Tabellen oben; acht Löcher des Fagotts gerechnet (RO12 a) | Quelle, acht Löcher Rechnung |
| Löcher der Saxophone | je Halbton eines, der Ort aus der Tonhöhe (RO10 a), die Größe nach dem Tenor (Jensch & Grothe 2021) | Rechnung; Kaminhöhe und Becher angenommen |
| Verlust an geschlossenen Polstern | 1,0 % (RO11-1 a) | an Messungen gestellt |
| Registerlöcher des Fagotts | Griffe aus Grifftabellen, Maße gesetzt (RO16 a) | Annahme |
| Blatt des Fagotts | Grothe 2014 | Messung |
| Blatt der Oboe | Öffnung und Breite nach Almeida u. a. 2007 | Quelle; Fläche übertragen, Resonanz ohne Messung |
| Blasdruck | Bereich nach Fuks & Sundberg 1996, darin je Taste gestimmt | Messung; die weiteren Grenzen für Sopran und Alt angenommen |
| Lippe | Schließdruck, Öffnung, Resonanz, Dämpfung je Taste gestimmt | Rechnung |
| Schwankung und Atemgeräusch | 1058 Töne aus Iowa, TinySOL und VCSL | Messung; am Tenor Tonhöhe und pp angenommen |
| Luftfluss | aus dem Modell | Rechnung; das Fagott liegt im Bereich von Grothe |
| Länge des Staccatos | 40 Noten eines Tenorsaxophons | Messung, auf die übrigen übertragen |
| Slap, Flatterzunge, Growl, Subtone, Zeiten von Bindung, *Slide*, *Fall*, *Doit* | — | Annahme, am Kern gewählt |

Jeder Wert der Tafel trägt Quelle und Belegkraft in der `.lvinst`. Die Impedanzen der UNSW und die Aufnahmen der TU Berlin dienten nur dem Vergleich; ihre Messwerte liegen nicht im Repo.

## Spielen

- **Stärke:** Blasdruck und Lippe ändern sich zusammen (RO14 a). Stufe, *Expression* und *breath* ergeben eine gemeinsame Stärke, höchstens ff; unter pp sinkt nur noch der Pegel.
- **Tonhöhe:** *pitch* und *vibrato* ändern den Takt der Rechnung, nicht das Rohr. So bleibt der Ton im Register; am Instrument biegt ihn die Lippe.
- **Linie *lip*:** fester klingt dunkler, lockerer heller.
- **Ansatz:** hart mit der Zunge, weich als Schalter (RO21 a, RO22 a).
- **Gebunden:** *Legato*, *Soft tongue*, *Slide*; an Klarinette und Saxophonen gleitet der *Slide*, an Oboe und Fagott läuft er über die Griffe.
- **Je Note:** *Staccato*, *Slap*, *Flutter tongue*, *Growl*, *Subtone*, *Fall*, *Doit*, Triller (RO24 a, RO25 a).
- **Atem:** Vorrat, Atemzeichen und *Breathe from notes* wie am Blech. *Spread* gibt es hier nicht (RO27 a).

## Zielgrößen

Schwellen aus [37-1 §8](2026-12-30_S325_zielgroessen.md). Fett: verfehlt.

| Zielgröße | Grenze | Klarinette | Sopran | Alt | Tenor | Oboe | Fagott |
|---|---|---|---|---|---|---|---|
| Töne ohne Zufall im Register, alle Tasten, neun Stärken hart und vier weich | alle | hält | hält | hält | hält | hält | hält |
| Dynamik pp nach ff (RO8 a) | Klarinette 22–30 LU, sonst 12–18 | **21,3** | 13,5 | 13,3 | 13,7 | 14,0 | **11,8** |
| Neigung mf (RO6 a) | Klarinette 3–4,5 LU je Oktave, sonst −1 bis +3 | 4,5 | 1,0 | 1,0 | **−1,2** | 0,2 | 0,0 |
| größter Sprung mf / ff (RO6 a) | 12 LU | 3,4 / 4,1 | 2,1 / 2,6 | 3,2 / 6,0 | 6,1 / 5,0 | 3,7 / 5,5 | 4,2 / 4,2 |
| in 120 ms da, mf / ff (RO9 a) | 85 % | 100 / 100 | 94 / 94 | **84** / 91 | 88 / 100 | 100 / 100 | 97 / 100 |
| Lautheit über den Umfang, Weg der App (LP3 a) | 15 LU | 11,0 | 4,3 | 5,6 | 5,0 | 2,0 | 4,6 |
| Klangfarbe (RO7 a), Gruppen gehalten | alle | 1 von 9 | alle | 1 von 6 | alle | 3 von 6 | 2 von 6 |

- **Tonhöhe:** höchstens 7,3 Cent daneben. Mit Zufall bleiben 1127 von 1128 Tönen im Register.
- **Klangfarbe zusammen:** 17 von 37 Gruppen. Auch die Sammlungen echter Instrumente halten nur 29 von 33. Für Sopran und Tenor gilt die weitere Schwelle, weil es nur eine Sammlung gibt.
- **Rechenzeit:** ein Ton mit Zufall und laufenden Linien bis 4,56 % der Echtzeit, der *Slide* über eine Oktave 4,1 bis 4,5 % im kleinsten Lauf; Grenze 4,6 %. Beim *Slide* bleibt kaum Spielraum.

## Bekannte Abweichungen

Gemessen, nicht gehört. Mit Wert im Test stehen die Klangfarbe und die verfehlten Schwellen in `werte/reed_pipe_known.txt`.

| Was | Zahl | Stand | Beleg |
|---|---|---|---|
| Klarinette, drittes Register (B5, C6): H8 bis H10 viel zu schwach | 16 bis 55 dB | Ursache nicht geprüft | [Stimmer](2026-12-31_S326_stimmer.md) §6 |
| Altsaxophon im pp, erstes Register zu hell | H3 bis H10 8 bis 15 dB zu stark | Aufnahmen dort selbst 10 bis 20 dB auseinander | Stimmer §1 |
| Fagott, zweites Register: H1 und H3 zu stark | 6 bis 9 dB | Ursache offen, eher am Rohr als am Blatt | Stimmer §1 |
| Luftfluss fällt mit der Stärke | 19 Tasten der Klarinette, 6 des Alts | bekannt, bis Fuks 1998 gelesen ist (RO26 a) | [Luftfluss](2026-12-31_S326_luftfluss.md) §5 |
| Weicher Ansatz gleitet an der Oboe | 14 von 81 Tönen, bis 110 ms | bekannt (RO22 a) | Stimmer §3 |
| Dynamik springt von Taste zu Taste | Oboe 8,2 bis 17,8 dB | bekannt | [Instrumente](2026-12-31_S326_instrumente_hoerliste.md) §5 |
| *Legato* springt aus dem Register | 36 von 4668 Tonpaaren, meist Tenor und Fagott | bekannt | [Bindung](2026-12-31_S326_bindung.md) §2 |
| *Legato* bricht bei Sprüngen ein | im Median 4 bis 11 dB | nicht mit Aufnahmen verglichen | Bindung §2 |
| Triller und *Slide* am Fagott | 28 von 279 und 24 von 222 verfehlt | bekannt (RO25 a) | [Triller](2026-12-31_S326_glissando_triller.md) §3 |
| Leises Staccato der Saxophone setzt langsam ein | rund 100 ms gegen 14 ms in Aufnahmen | bekannt | [Zunge und Klang](2026-12-31_S326_zunge_klang.md) §5 |
| Geräusch über 8 kHz zu schwach | Oboe 9 bis 21, Klarinette 3 bis 20 dB | bekannt | [Schwankung](2026-12-30_S326_schwankung_atem.md) §3 |

## Loops und Hörliste

- Beispiele unter `asset/loop/modelled_instruments/`: `woodwinds_demo` (acht Takte, eigene Komposition), je Instrument ein Loop mit 16 Spielweisen.
- Ganzes Stück unter `full/`: Mozart, Trio KV 498 „Kegelstatt“, drei Sätze (`mozart_kv498_1_demo` bis `_3_demo`) für Klarinette, Viola und Flügel (RO31 a).
- Hörliste `rohrblatt_37` (144 Klänge, 113 Punkte), **ungehört**. Sie löst IC `08_rohrblatt_rohr` ab (LG1 a).

## Prüfung

- **Bezug:** `werte/reed_pipe.txt` (gestimmte Kurven), `reed_pipe_core.txt` (Abdrücke), `reed_pipe_known.txt` (bekannte Abweichungen), vom Kern selbst geschrieben. Nach einer Änderung am Klang in dieser
  Reihenfolge neu: Kurven, Abdrücke, bekannte Abweichungen, die `.lvinst` (`LUMIVIZ_REED_PIPE_INSTRUMENTS_WRITE=1`), Loop-Werte, Klangfassung.
- **Tests:** `test_InstrumentModelsPipe`, `test_InstrumentModelsReedPipe`, `test_InstrumentModelsWoodwind` (Unit), `test_InstrumentMeasureReedPipe` (Referenz), `test_LoopReedPipe`,
  `test_LoopReedPipeListening` (Integration); enger Satz `*37-*` in allen drei Programmen.

## Offen

1. **Hören:** `rohrblatt_37`, `woodwinds_demo` und KV 498; zuerst Slap, Flatterzunge, Growl und Subtone. Daran hängen RO22 a und RO25 a.
2. **Zu lesen:** Fuks 1998 (Luftfluss an vier Instrumenten); die Datei war nicht zu laden. Daran hängt RO26 a.
3. **Keine Messung gefunden** für: Registerlöcher des Fagotts, Fläche und Resonanz des Oboenrohrs, Löcher des Sopransaxophons, die Spielweisen der Zunge.
4. **Am Blech prüfen:** ob das Messfenster, das an den Saxophonen von Iowa falsche Pegelschwankungen gab, auch die Zielwerte aus S279 verfälscht.

## Eigene Berichte und Recherchen

- [Quellen und Lücken](2026-12-30_S324_quellen_und_luecken.md) — was je Instrument belegt ist und was fehlt (S324).
- [Zielgrößen aus Aufnahmen](2026-12-30_S325_zielgroessen.md) — Lautheit, Dynamik, Klangfarbe, Einschwingen je Instrument (37-1, S325).
- [Tonlöcher und Griffe](2026-12-30_S325_tonloecher_griffe.md) — Tonlöcher in der Bohrung, Stimmung je Griff an Klarinette, Oboe,
  Fagott, Vergleich mit gemessenen Impedanzen (37-2, S325).
- [Löcher der Saxophone, Nebenlöcher des Fagotts](2026-12-30_S325_loecher_saxophon_fagott.md) — drei Wege an Sopran, Alt, Tenor, Verlust an den Polstern,
  fehlende Töne und Dämpfung des Fagotts (37-3, S325; RO10 a, RO11-1 a, RO12 a).
- [Prüfstand im Zeitbereich](2026-12-30_S325_pruefstand_zeitbereich.md) — zwei veröffentlichte Rechnungen nachgestellt, Bauart des Rohrs, welche
  Mode sich an Klarinette und Tenor hält (37-4, S325; RO13 a).
- [Weg der Stärke](2026-12-30_S325_weg_der_staerke.md) — Strahlverlust im Registerloch, Lippe und Blasdruck je Taste an allen vier
  Einzelrohrblättern, Prüfung gegen die Schwellen (37-5, S325; RO14 a, RO15 a).
- [Doppelrohrblatt](2026-12-30_S326_doppelrohrblatt.md) — Oboe und Fagott: Kennlinie, Rohrkanal in der Bohrung, Lippe und Blasdruck je Taste (37-6, S326;
  RO16 a).
- [Teilplan des Kerns](2026-12-30_S326_teilplan_kern.md) — Schnittfolge 37-7a bis 37-7g, Messung zur Rate (S326; RO17 a bis RO20 a).
- [Rohr je Griff](2026-12-30_S326_rohr_je_griff.md) — der Baustein `woodwind/Pipe` gegen die ganze Bohrung und die Töne der Proben, Ladezeit (37-7a, S326).
- [Blatt und Zeitschritt](2026-12-30_S326_blatt_zeitschritt.md) — das Blatt unter der Lippe am Rohr: Rechenzeit, die Töne der Proben, Spiegelungen bei 48 kHz (37-7b, S326).
- [Klangfarbe, Ansatz, zweite Resonanz](2026-12-30_S326_klangfarbe_ansatz.md) — zwei Fehler des Rohrs behoben, das Fagott gegen Grothes Messung im Blatt, Arten des weichen Ansatzes (37-7c, S326).
- [Kern `reedPipe`](2026-12-30_S326_kern_reedpipe.md) — Tafel und Vorlagen, Wirkung der Linien, der Weg der Lippe, Rechenzeit (37-7d, S326; RO21 a).
- [Schwankung und Atemgeräusch](2026-12-30_S326_schwankung_atem.md) — an 1058 Tönen gemessen, die Werte je Instrument, Berichtigung zu 37-1 (37-7e, S326).
- [Stimmer, Wächter, Abschluss des Kerns](2026-12-31_S326_stimmer.md) — jede Taste spielt ihr Register, die Schwellen aus 37-1, Gleiten im weichen Ansatz (37-7f und 37-7g, S326).
- [Bindung im Kern](2026-12-31_S326_bindung.md) — Legato über Griffwechsel und *Soft tongue*, an Tonpaaren gemessen (37-8a, S326).
- [Slide, Bend, Triller, Fall und Doit](2026-12-31_S326_glissando_triller.md) — die Tonhöhe gegen das Ziel, Grenzen je Lage, schnellere Faltung (37-8b, S326).
- [Staccato, Slap, Flatterzunge, Growl und Subtone](2026-12-31_S326_zunge_klang.md) — Belege und Annahmen, Register und Klang gegen den einfachen Ton (37-8c, S326).
- [Luftfluss und Atmung](2026-12-31_S326_luftfluss.md) — der Fluss je Taste und Stärke aus dem Modell, Vorrat und Atemzeichen, Klarinette und Altsaxophon gegen Fuks (37-8d, S326).
- [Spielweisen in der App](2026-12-31_S326_app_spielweisen.md) — Note, Datei, Planung, Luftverbrauch von Subtone und Staccato, Editor (37-8e, S326).
- [Instrumente, Loops, Hörliste](2026-12-31_S326_instrumente_hoerliste.md) — die sechs `.lvinst` mit Pegel und Umfang, MIDI, `woodwinds_demo`, `rohrblatt_37`, Befund zur Dynamik der Oboe (37-9, S326; RO28 a bis RO30 a).
- [Ganzes Stück](recherche/2026-12-31_S326_ganze_stuecke_rohrblatt.md) — Kandidaten für 37-10, Wahl, Tempo, Umsetzung und Balance von KV 498 (S326; RO31 a bis RO33 a).
- [recherche/](recherche/) — die Berichte der Werkbank
  [rb01](recherche/2026-12-30_S324_quellen_werkbank_rb01.md) (Quellen),
  [rb11](recherche/2026-12-30_S324_grundlagen_werkbank_rb11.md) (Rechnung),
  [rb21](recherche/2026-12-30_S325_bohrungen_werkbank_rb21.md) (Bohrungen, Tonlöcher) und
  [rb22](recherche/2026-12-30_S325_blatt_lippe_werkbank_rb22.md) (Blatt, Lippe, Blasdruck), mit Befunden des Gegenlesens im Kopf.
- [Bestandsaufnahme S274](2026-12-14_S274_bestandsaufnahme.md) und
  [Messung der Vorlage am Ton, S311](../anbindung-ic/2026-12-26_S311_befund_fuenf_vorlagen.md).

## Aus InstrumentsCalculation

- [ic/](ic/README.md) — die Vorarbeiten aus IC unverändert (Modellentwurf, Modell, Messplan, offene Fragen, Recherchen); Wortlaut wie in IC, nur die Links gerichtet.
- Rechenkern und Stimmwerkzeug als Vorlage (`klassen/08_rohrblatt_rohr`, `werkzeuge/stimme_rohrblatt.cpp`): nicht übernommen (RO4 a), **seit S326 archiviert** unter
  `E:\archive\LumiViz\entfernt\S326_37-11_harvest_klasse8` (mit `SHA256SUMS`), im Git-Verlauf zuletzt im Commit `8d0550b5`. Die Bestandsaufnahme S274 nennt noch die alten Pfade.
- Hörliste aus IC: seit S326 abgelöst durch `rohrblatt_37` — die Kopie unter `hoertest/listen/ic/08_rohrblatt_rohr/` ist entfernt, Liste und Klänge liegen mit `abgeloest.txt` im Archiv
  `E:\archive\LumiViz\hoerproben\IC\08_rohrblatt_rohr\`.
- Fremde Arbeiten: `…\cmake\quellen\rohrblatt-rohr\` (Index [`../../archiv/Index_quellen.md`](../../archiv/Index_quellen.md)).
