# Hörtests

Hier liegen die Hörtests von LumiViz: Kataloge der Merkmale, Listen und Antworten. Durchgeführt werden sie mit dem
Werkzeug **HoerTest_Helper** (`…\Visuals_Project\cmake\HoerTest_Helper`, Konzept dort `docs/Konzept.md`; Entscheide
HT1 a bis HT9 a, S166).

**Versioniert** (HT8 a):
- Kataloge (`merkmale/`), Listen (`listen/<liste>/`), Antworten und Auswertungen (`ergebnisse/<liste>/`);
- je Liste `klaenge.sha256`: Abdruck jedes Klangs und der Befehl, der sie schreibt.

**Nicht im Repo — der Hörort** (seit S182, AU3, AU3-1 a): die Klänge liegen mit einer Kopie der Liste unter
`…\Visuals_Project\cmake\hoerproben\<LumiViz|IC>\<liste>\` (Liste, `klaenge.sha256`, `klaenge/` beisammen,
wie das Konzept §11/§12 es verlangt); gehört wird dort, mit `…\Hoerproben\_werkzeug\Hoertest\Hoertest.exe`. Die Fälle,
die eine Liste schreiben, schreiben an den Hörort und legen `liste.json` und `klaenge.sha256` danach hierher
(`ListeningListStore.hpp`); der Fall `*Hoerlisten AU3-1*` prüft, dass beide gleich sind. Ist ein Test gehört und
ausgewertet, kommt `abgeschlossen.pass` in den Ordner am Hörort, dann darf er ins Archiv. Der Abdruck bindet jede
Antwort an die gehörten Klänge.

## Stand nach Stufe 34 (S299, 34l-3)

Die Listen der gerechneten Instrumente, alle **ungehört**. Je Klasse gilt nur die Liste von LumiViz (LG1 a); die
IC-Listen 01, 02, 03 (S323), 04, 05, 07, 08 (S326), 10 sind abgelöst und liegen mit `abgeloest.txt` im Archiv
(`E:\archive\LumiViz\hoerproben\IC\`), ihre Kopien im Repo sind entfernt.

| Liste | Klasse, Stufe | Klänge / Punkte | Klänge liegen | Hängt daran |
|---|---|---|---|---|
| `stab_34g` | Platte und Stab, 34g (S178) | 94 / 88 | nur im Archiv `…\hoerproben\LumiViz\stab_34g` | — |
| `membran_34h` | Membran, 34h (S179) | 38 / 38 | nur im Archiv | — |
| `klasse1_34i` | Hammer und Saite ohne Flügel, Clavinet, 34i (S181, neu S187) | 72 / 64 | nur im Archiv | — |
| `zunge_34j` | Durchschlagende Zunge, 34j (S192) | 53 / 51 | nur im Archiv | — |
| `zupf_34k` | Gezupfte Saite, 34k (S244) | 75 / 64 | Systemplatte und Archiv | — |
| `blech_34m` | Lippe und Rohr, 34m (S278) | 63 / 57 | Systemplatte und Archiv | — |
| `alphorn_lippe_34m10g` | Alphorn, alte gegen neue Lippe (S293) | 32 / 16 | Systemplatte und Archiv | LL2 a |
| `boegen_34m10h5` | Blech, ganze Stücke gebunden gegen gestoßen (S297) | 30 / 15 | Systemplatte und Archiv | BH1 a, BH4 a, KH7 a |

Zum Hören: die vier Listen, die nur im Archiv liegen, vorher auf die Systemplatte unter `…\cmake\hoerproben\LumiViz\`
zurücklegen (sie kamen vor der Regel „erst mit `abgeschlossen.pass` ins Archiv“ dorthin). Die Kerne haben sich seit dem
Schreiben dieser Listen zum Teil geändert (Stimmung, Expression an der Zunge seit XB1 a): eine Liste vor dem Hören mit
ihrem Befehl in `klaenge.sha256` neu schreiben und den Abdruck vergleichen. Geprüft wird jede mit
`Hoertest.exe --liste-pruefen <ordner>\liste.json`; ist sie gehört, kommt `abgeschlossen.pass` in ihren Ordner.

## Bestand

| Liste | Inhalt | Antworten |
|---|---|---|
| `luftstrahl_38` | Flöten und Pfeifenorgel des Kerns `jetPipe` (Stufe 38-9, S331): Querflöte, Altflöte, Shakuhachi in drei Lagen und Stärken, die Orgel in vier Lagen, ihre Spielweisen, `flutes_demo`, Vergleiche mit Aufnahmen (Iowa MIS, frei verwendbar; VCSL, CC0; Lisa Lim / OLPC, CC BY 3.0); 79 Klänge, 63 Punkte, −23 LUFS. Geschrieben mit `LUMIVIZ_38_9_WAV` und `LUMIVIZ_38_9_RECORDINGS` (`test_LoopJetPipeListening.cpp`); Systemplatte und Archiv | — |
| `rohrblatt_37` | Rohrblattinstrumente des Kerns `reedPipe` (Stufe 37-9, S326): Klarinette, Sopran-, Alt- und Tenorsaxophon, Oboe, Fagott in drei Lagen und Stärken, ihre Spielweisen, `woodwinds_demo`, Vergleiche mit Aufnahmen (TinySOL, CC BY 4.0; Iowa MIS, frei verwendbar; VCSL, CC0); 144 Klänge, 113 Punkte, −23 LUFS. Geschrieben mit `LUMIVIZ_37_9_WAV` und `LUMIVIZ_37_9_RECORDINGS` (`test_LoopReedPipeListening.cpp`); Systemplatte und Archiv | — |
| `bogen_36` | Streichinstrumente des Kerns `bowedString` (Stufe 36-10f, S323): Violine, Viola, Cello in drei Lagen und Stärken, elf Spielweisen, die drei Gruppen, `bowed_strings_demo`, 27 Paare gegen Aufnahmen (TinySOL, CC BY 4.0; VSCO 2 CE, CC0); 115 Klänge, 88 Punkte, −23 LUFS. Geschrieben mit `LUMIVIZ_36_10F_WAV` und `LUMIVIZ_36_10F_RECORDINGS` (Fall `Loop bow 36-10f*`); Systemplatte und Archiv. Der Kontrabass liegt als `bogen_36_kontrabass` nur am Hörort, nicht im Repo (BO16 a) | — |
| `ensemble_36` | Streicher-Ensemble (Stufe 36-9e, S323): vier gegen acht Stimmen als Phrase und an neun Tönen, Streuung von Stimmung und Einsatz, ein Violinkörper gegen drei, dazu sechs Aufnahmen echter Gruppen (VSCO 2 CE, CC0); 34 Klänge, 30 Punkte (23 Paare), −23 LUFS. Geschrieben mit `LUMIVIZ_36_9E_WAV` und `LUMIVIZ_36_9E_RECORDINGS` (Fall `Loop section 36-9e*`); Systemplatte und Archiv. Hängt daran: BO36 a, BO37 a, BO38 a, BO39 a | — |
| `fluegel_31i_bespannt` | dieselben Klänge und Paare mit dem bespannten Boden (LT2 a, LT3 a) und dem Satz der wiederholten Suche (31i-5, S307); 60 Klänge, 42 blinde Paare, −31,8 LUFS | — |
| `fluegel_31i` | **Abgelöst durch `fluegel_31i_bespannt`** (S307: der Boden klingt anders). Der Flügel heute gegen den Satz der Suche (31i-5, S307, FW1 a): acht gemessene Tasten, dazu gegen die Aufnahme *Salamander*; fünf Tasten dazwischen, vier chromatische Tonleitern, drei Stückanfänge; 60 Klänge, 42 blinde Paare, −30,5 LUFS | fünf Paare (pn), alter Boden |
| `stufe_31h` | Abschluss der Stufe 31 (S304): `grand_piano` in drei Lagen und Stärken, die zwei Glasflügel dagegen (Töne und zwei Takte des Beispiels), mit und ohne Geräusche der Mechanik, Una corda, sechs Registrierungen des Cembalos; 30 Klänge, 30 Punkte (13 Paare), −27,2 LUFS. Geschrieben mit `LUMIVIZ_31H_WAV=…\cmake\hoerproben\LumiViz\stufe_31h LumiViz.IntegrationTests --test-case="Loop Stufe 31h Hoerproben*"`; Systemplatte und Archiv | — |
| `membran_34h` | die sieben Trommeln des Kerns `membrane` (Stufe 34h, S179), Stärken und Spielweisen, IC gegen Synth | — |
| `klasse1_34i` | Upright, Honky-tonk, CP-70, Clavinet (Stufe 34i, S181), Paare zum Namen des Clavinets; seit S186 (LG1 a) dazu Hackbrett und Cimbalom als Deluxe (nicht ausgeliefert, KL1 a) mit je einem Paar Mitschwingen je Clip; seit LV-6 (S186) das Honky-tonk auch an Taste 41 und ohne Honky-tonk 26 (= Upright); seit HS-3 a (S187, Hammer nach Kartofelev & Stulov 2014) neu gerechnet, die bisher stillen Klänge (103 a-30, CP-70 95 a-30) klingen — 72 Klänge, 64 Punkte, −33,1 LUFS | — |
| `ic/<klasse>` | seit S326 drei Listen aus InstrumentsCalculation (06, 09, 11; 08 abgelöst durch `rohrblatt_37`, 03 seit S323 durch `bogen_36`, 02 und 07 seit S299 durch `zupf_34k` und `blech_34m`, 10 schon S192 durch `zunge_34j`; bis S299 acht: übergeben S182, nachgeregelt S186 PN1 a; seit LV-6 ohne gleich klingende Klänge und ohne Klänge, die nicht auf ihrem Ton stehen — 02, 07, 08, 09 kleiner; offene Befunde in `docs/modellierung/anbindung-ic/ic/UEBERGABE_LUMIVIZ_HOERTEST.md`). **01, 04, 05 abgelöst** (S186, LG1 a) durch `klasse1_34i`, `stab_34g`, `membran_34h`: für die Klassen 1, 4, 5 gelten nur die Listen von LumiViz; am Hörort liegen sie mit `abgeloest.txt`, ungehört | — |
| `stab_34g` | die neun Stabspiele des Kerns `bar` (Stufe 34g, S178): je Instrument drei Lagen bei a-30 / a-12 / a0 mit Frage, dazu 9 blinde Paare IC gegen `synth_marimba` / `synth_vibraphone` / `synth_kalimba` (IK2-8 a); seit S186 (LG1 a) dazu die Steeldrum als Deluxe (nicht ausgeliefert, KS4 a; Tonfelder Platzhalter), ihre Punkte am Ende; seit LV-6 (S186) von der Kalimba je Ton nur a-12 (ihre Stärken klingen gleich, LV6-1 a). 94 Klänge, 88 Punkte, −25,9 LUFS (seit HS-3 a, S187, die Celesta neu); 5 pp-Klänge in der Höhe still, nicht in der Liste (PN2 a, Befund am Modell). Geschrieben mit `LUMIVIZ_34G_WAV=…\cmake\hoerproben\LumiViz\stab_34g LumiViz.ReferenceTests --test-case="Loop Stab 34g Hoerproben*"`, geprüft mit `Hoertest.exe --liste-pruefen` | 2 der Fassung vom 08.11. (neu zu hören, HL1 a; seit LV-6 alle Klänge neu skaliert) |
| `pv1` | Flügel nach PV1 a: A1, C4, C6 je p / mf / ff, *Salamander* / Vorgabe / Suche „ohne A4“, 27 Paare und 3 Kontrollen (`Spielweisen_Konzept.md` §4.1 „8.5 Hörproben (S166)“). **Abgeschlossen als Stand vor HS-3** (S187, HS3-2 a): Vorgabe und Suche sind mit dem Hammer vor Kartofelev & Stulov 2014 gerechnet, die Werte der Suche an ihm gesetzt — nicht weiter hören, nicht neu rechnen; der heutige Flügel steht in `stufe_31h` | 4 von 30 (2026-10-30, Patrik), mit dem Behelf `tools/hoertest/` |

Die Liste `pv1` steht noch im Format des Behelfs (`hoertest_behelf.json`, Antworten `antworten_behelf.jsonl`). Mit
Stufe S2 von HoerTest_Helper wird sie ins Listenformat übertragen; dann entfällt `tools/hoertest/` (Offene_Punkte
31d-8 · 8.5-HT). Die Klänge liegen am Hörort unter `…\cmake\hoerproben\LumiViz\hoerproben_pv1\` (bis S182 unter
`.claude/handover/`).
