# Gezupfte Saite (Gitarre, Bass, Ukulele, Violine gezupft; Cembalo, Harfe, Laute, Oud, Gitarre auf dem Kern `pluckedString`)

## Entscheide (SSOT)
`docs/audio/Saiten_Konzept.md` — Verfahren *Classic*, *Extended KS*, *Waveguide*, Tonabnehmer, Korpus, Spielweisen
(S132–S138).

## Recherchen
| Datei / Ordner | Thema |
|---|---|
| [recherche/2026-10-18_S132_korpus_tonabnehmer_messwerte.md](recherche/2026-10-18_S132_korpus_tonabnehmer_messwerte.md) | Korpus (Wright 1996, Hess 2013, Brown 2004, Jansson, Bissinger 2008) und Tonabnehmer (Zollner, Zollner/Zwicker 2019) — bis S146 Saiten_Konzept §6, §6b |
| [recherche/2026-10-18_S134_spielweisen_vorgaben_24c/](recherche/2026-10-18_S134_spielweisen_vorgaben_24c/bericht.md) | Vorgaben Up level, Mute, Tap level, Touch; Messungen an IDMT-SMT-Guitar/-Bass, Skripte und Rohtabellen (bis S146 unter `.claude/handover/recherche_24c/`) |
| [recherche/2026-10-19_S136_saitenabstand_spread_24f/](recherche/2026-10-19_S136_saitenabstand_spread_24f/bericht.md) | Saitenabstand je Bauart, Vorgabe Spread — Bericht (bis S146 `.claude/handover/recherche_24f/`) |
| [recherche/2026-10-19_S136_saitenabstand_spread_befund.md](recherche/2026-10-19_S136_saitenabstand_spread_befund.md) | der Befund daraus — bis S146 Saiten_Konzept §6c |
| [recherche/2026-10-19_S136_verbundene_noten_25/](recherche/2026-10-19_S136_verbundene_noten_25/bericht.md) | Hammer-on, Pull-off, Slide, Bend: Literatur und Messungen, Skripte (bis S146 `.claude/handover/recherche_25/`) |
| §3 S-K9 a, §5o in `docs/audio/Saiten_Konzept.md` | Luftraum der Klassikgitarre nach Wright (Satz TOP26); Herleitungen der Vorgaben der Spielweisen |

Die Berichte der Agenten aus S132/S133 (Korpus, Saitenverfahren) sind nicht abgelegt worden; ihr Befund steht in der
Datei zu S132.

## Quellen (nur lokal, `…\cmake\quellen\gezupfte-saite\`, seit S182; Index `../../archiv/Index_quellen.md`)
Wright 1996, *The Acoustics and Psychoacoustics of the Guitar* (Diss. Cardiff) — „All rights reserved“ auf
hakwright.co.uk, deshalb seit S146 nicht mehr versioniert (vorher unter `docs/audio/quellen/`).

## Noch offen
Der Gitarrenkorpus nach KB1 a auf die gemeinsame Grundlage (`../koerper/`).

## Befunde
- [2026-11-12_S192_befund_ic_vorlage.md](2026-11-12_S192_befund_ic_vorlage.md) — die IC-Vorlage der Klasse 2 am Ton
  gemessen, vor dem Teilplan 34k: keines der fünf Instrumente hält 15 LU über den Umfang (18,6–36,1 LU), der Tastenstoß
  des Cembalos ist stumm, die Harfe im Clip braucht 14 % der Echtzeit. Programm und Rohausgabe unter [proben/](proben).
- [2026-11-12_S193_gegenprobe_ursachen.md](2026-11-12_S193_gegenprobe_ursachen.md) — woran das Gefälle hängt: der Zupf
  als Kraftstoß fester Dauer und wenige scharfe Stegmoden (mit beidem behoben Sprünge 1,9–4,2 LU statt bis 21,8 LU);
  Mitschwingen je Note ist linear und kostet an der Gitarre 1,1–1,3 %, an der Harfe mit allen Saiten 9,4–9,9 % der
  Echtzeit. Programme und Rohausgaben unter [proben/](proben).

- [2026-11-12_S195_ziele_aufnahmen.md](2026-11-12_S195_ziele_aufnahmen.md) — Ziele an Aufnahmen (VCSL, Iowa MIS) mit
  der Messkette des Wächters: Cembali 6,1–13,6 LU über den Umfang, Konzertharfe 17,8 LU (ab D2 10,8 LU), Sprünge bis
  11,3 LU; Ausklang und Dynamik je Lage. Laute und Oud ohne Aufnahme.
- [2026-11-12_S195_probe_statistik_ohne_bauplan.md](2026-11-12_S195_probe_statistik_ohne_bauplan.md) — Probe 34k-5: der
  statistische Teil von `InstrumentBody` liefert ohne Bauplan keine Moden; Plattenformeln treffen nur die Größenordnung.
- [2026-11-12_S195_oud_erster_fall.md](2026-11-12_S195_oud_erster_fall.md) — erster Fall nach KQ6 a: der Ersatz-Bauplan
  der Oud trifft die erste gemessene Mode, mit keiner Deckendicke alle vier innerhalb von 10 % (ohne Schalllöcher).
- [2026-11-13_S197_laute.md](2026-11-13_S197_laute.md) — die Laute (KQ11 a, KQ12 a): gemessene Stegadmittanz
  (Woodhouse 2021 Abb. 1) am Bild gelesen, Form der Rauwolf-Laute aus dem Vektor-PDF mal 625/677,4, Stegleiste und
  Saitenlast im Vergleich; vier Spitzen in Lage (−1,8 / −4,6 / −1,3 / +3,6 %) und Höhe (−0,3 / +4,7 / −2,7 / +0,6 dB).
- [2026-11-13_S197_cembalo.md](2026-11-13_S197_cembalo.md) — das Cembalo (KQ13 a–KQ16 a): der Boden des Dulcken 1755
  aus den Abbildungen von Bader u. a. 2025 gelesen (Geometrie, gemessene Dicke als Raster), Saiten Taskin; Helmholtz
  bei starrer Wand 37 Hz wie die Quelle, gekoppelte Luftmode 31,7 Hz (−14 % gegen die Messung, bekannte Abweichung).

## Recherche S195 (34k-4)
Unter [recherche/](recherche): vier Agentenberichte (`…_cembalo_quellen.md`, `…_harfe_quellen.md`,
`…_laute_oud_quellen.md`, `…_klassische_gitarre_quellen.md`, unverändert), die
[Ladeliste](recherche/2026-11-12_S195_ladeliste.md) mit dem Stand nach QZ1 a und der
[Gegenlese-Befund](recherche/2026-11-12_S195_gegenlesen.md) — **maßgebend ist, was dort am Original bestätigt ist**; was
nur im Agentenbericht steht, ist nicht geprüft. Die Dateien liegen unter `…\cmake\quellen\gezupfte-saite\` (41 Dateien,
`SHA256SUMS`).

## Stufe 34k (Cembalo, Harfe, Laute, Oud, Gitarre auf dem Kern `pluckedString`)
Entscheide GZ1 a–GZ4 a, GZ1-1 a und der Teilplan 34k-1 bis 34k-11 stehen in `docs/audio/Instrumente_IC_Konzept.md` §6
(S193); dort auch die Haltepunkte 34k-4 und 34k-5 mit KQ1 a bis KQ7 a (S195): Harfe nach Bell 1988 (Salvi „Orchestra“,
46 Saiten, Bauplan), Cembalo Taskin 1769, Gitarre mit Modalfit am Archiv Mores, Laute und Oud mit Ersatz-Bauplan;
`InstrumentBody` bekommt Löcher (KQ7 a).

**Stand (S244): Stufe 34k fertig.** Die fünf Instrumente werden mitgeliefert (`asset/loop/instruments/harpsichord`, `concert_harp`, `classical_guitar`, `lute`, `oud.lvinst`), gestimmt (Tafel des Umlauf-Filters, UT1 a), auf dem Pegel des Bezugs, mit Loops der Nuancen und dem Beispiel `plucked_strings_demo` unter `asset/loop/modelled_instruments/`, der Hörliste `zupf_34k` (löst IC `02_zupf_saite` ab, LG1 a) und dem Creator-Fall der Laute. Lautheit über den Umfang im Weg der App (LP3 a): Cembalo 5,5, Gitarre 7,8, Laute 14,0, Oud 14,2 LU, die Harfe ab D2 20,7 LU gegen 22 LU (LP4 a nach KQ34 a). Was in 34k offen bleibt, steht im Konzept §6 unter „Nicht in 34k“ und in den bekannten Abweichungen (Oud Ziel 2 und KQ37 a, KQ70 a an der Harfe, Tapping am Basschor der Oud, Flageolett an vier Stellen). Journal J76–J90.

### Luftraum und Steg gegen `bodyImpulseResponse` (IK2-10 a, GZ4 a)

IK2-10 a (S173) sah für die Klasse 2 die Faltung mit `bodyImpulseResponse` (LumiViz, Stufe 23) vor und verlangte einen Vergleich mit dem Luftraum von IC (`gemeinsam/Koerper`). GZ4 a (S193) hat das für die Klasse 2 berichtigt, bevor gebaut wurde: Steg und Abstrahlung kommen aus **einem** Körper nach KB1 a. Der Grund war ein Befund an der IC-Vorlage ([2026-11-12_S192_befund_ic_vorlage.md](2026-11-12_S192_befund_ic_vorlage.md), [2026-11-12_S193_gegenprobe_ursachen.md](2026-11-12_S193_gegenprobe_ursachen.md)): die Sprünge der Lautheit von Taste zu Taste sitzen am Steg, also in der Saitenschleife — eine Faltung nach dem Kern ändert sie nicht, und ein einziger gemessener Gitarrenkorpus hinter Cembalo, Harfe, Laute und Oud wäre an vier Instrumenten falsch.

| | `bodyImpulseResponse` (IK2-10 a wörtlich) | Körper aus `InstrumentBody` (GZ4 a, gebaut) |
|---|---|---|
| Woher | eine gemessene Antwort (Gitarre), für alle gleich | je Instrument ein Bauplan (Cembalo Taskin 1769, Harfe nach Bell 1988, Laute, Oud) oder ein Modalfit an der Messung (Gitarre g34, Archiv Mores) |
| Steg | keiner — die Saite endet starr, der Körper wirkt erst nach dem Kern | die Moden des Körpers am Stegpunkt jeder Taste bzw. Saite im Tonauftrag (34k-7b, J79), Rückwirkung auf die Saite und Mitschwingen über denselben Steg |
| Luft | nur, was in der Messung steckt | Öffnungen und Hohlraum, an der Harfe als Rohr längs mit Öffnungen aus ihrer Geometrie (KQ59 a, KQ71 a / KQ72 a) |
| Hörort | das Mikrofon der Messung | Hörorte des Körpers (`front` bzw. `left` / `right`), für die Prüfung 16 Orte in 2,06 m (KQ36 a) |
| Sprünge je Taste | unverändert aus der Saite | aus dem Steg — an echten Instrumenten gemessen und gegen die TU-Aufnahmen geprüft (KQ34 a, KQ36 a) |

Der Vergleich, den IK2-10 a verlangte, ist damit nicht als Hörprobe zweier Wege geführt worden, sondern gemessen gegen außen: am gebauten Kern über 16 Orte (Messung S232: Cembalo 5,9, Harfe ab D2 11,8, Gitarre 12,6, Laute 15,4, Oud 18,5 LU Spanne; TU-Harfe 22,0 LU, TU-Gitarre 14,4 LU) und in der App (LP3 a, oben). Der Luftraum von IC wurde nicht übernommen; seine Rolle hat `InstrumentBody/AirCavity.hpp` (KQ10 a, KQ17 a, KQ59 a). `bodyImpulseResponse` bleibt das Verfahren der Saiten der App (`guitar`, `nylon_guitar` und die übrigen aus 23g); die Hörliste `zupf_34k` stellt `classical_guitar` gegen `nylon_guitar`.

**Herleitung des Kerns, Rechenfassung 2 (34k-6):** [2026-11-18_S205_herleitung.md](2026-11-18_S205_herleitung.md) — der Rechenweg vom Zupf bis zum Hörort mit Gleichung, Wert, Belegkraft und Probe je Schritt (Saite, Zupf, Steg, Ausgang, Mitschwingen, Cembalo, Zeitschritt, Umlauf-Filter, Bend), der Stand der Zielgrößen und die offenen Stellen vor 34k-7. Entscheide bleiben im Konzept §6.

## Aus InstrumentsCalculation (S182)

Die IC-Vorlage der Klasse 2 (`harvest/instruments-calculation/rechnung/klassen/02_zupf_saite`) ist seit 34k-11 (S244) gelöscht, zuletzt im Commit `0829797b` — für `../anbindung-ic/abdruck_zupf.bat` und die Proben S192 / S193 von dort holen (`git archive 0829797b harvest/instruments-calculation/rechnung`).

- [ic/](ic/) — die Vorarbeiten aus IC zu Klasse 2 (Cembalo, Harfe, Gitarre, Laute, Oud; Stufe 34k) (Auflösung von IC, AU1 a / AU1-1 a): Wortlaut unverändert, nur die Links gerichtet.
