# Klasse 6 Becken und Gong — Bestandsaufnahme der IC-Vorlage vor einem Teilplan

> **Sitzung:** LumiViz S274 (Agent, Bestandsaufnahme vor einem Teilplan)  
> **Datum:** 2026-12-14  
> **Stand:** nur gelesen, nichts gerechnet

Gelesen: die Vorlage `harvest/instruments-calculation/rechnung/klassen/06_becken_gong/` (`Becken.hpp` 122 Zeilen,
`Becken.cpp` 387, `Defaults.cpp` 114, `test_becken.cpp` 143), die IC-Doku unter `ic/` (README, modell-entwurf, modell,
offen, offene-fragen, messplan, quellen, aufnahmen, `recherche/2026-10-26_physik_rechenverfahren.md` in Auszügen), das
Konzept `docs/audio/Instrumente_IC_Konzept.md` (Stellen zu Becken), die Archiv-Indizes und die Köpfe der Bausteine in
LumiViz. Nicht gelesen: `harvest/…/gemeinsam/Werkzeug.hpp` (`peak`, `echtzeitAnteil`, `fingerprint`), der IC-Abdruck
`becken_Crash_e80`, die Hörproben selbst. Abkürzungen: **V** = Vorlage `harvest/instruments-calculation/rechnung/klassen/
06_becken_gong/`, **D** = `projects/apps/LumiViz/docs/modellierung/becken-gong/ic/`.

## 1. Instrumente der Vorlage

Sieben Vorgaben, alle als **flache freie Kreisplatte** aus B20, Kennzeichen „ungemessen“ (V/`Defaults.cpp:3-4`,
`:169`):

| Instrument | Note (Rolle im Kit) | Ø | Dicke | `toHz` | Schlägel | Stelle |
|---|---|---|---|---|---|---|
| Tamtam | 52 | 28″ | 1,6 mm | 1200 | Filz 0,25 kg, Q0 2·10⁵, 0,5–4 m/s | V/`Defaults.cpp:175-185` |
| Gong | 52 | 17″ | 2,0 mm | 2000 | 0,15 kg, Q0 5·10⁵, 0,5–4 m/s; **ohne Kuppe** | `:187-197` |
| Crash | 49 | 18″ | 0,9 mm | 2500 | Stock 0,03 kg, Q0 2·10⁷ N/m^1,5, 1–8 m/s | `:199-204`, Stock `:163-168` |
| China | 52 | 18″ | 0,8 mm | 2500 | Stock; **umgebogene Krempe fehlt** | `:206-211` |
| Splash | 55 | 10″ | 0,7 mm | 3000 | Stock | `:213-218` |
| Ride | 51 | 20″ | 1,3 mm | 2500 | Stock | `:220-225` |
| Hi-Hat | 42 | 14″ | 1,0 mm | 3000 | Stock; `hihat = true` | `:227-234` |

- **Tonhöhe / Umfang:** keine. Die Vorlage kennt keine Tonhöhe und keinen Umfang; `note` ist nur die Rolle im Kit
  (V/`Becken.hpp:70`). Tamtam, Gong und China tragen alle Note 52 (V/`Defaults.cpp:177, 189, 208`) — Befund: die
  Rollen fallen zusammen. Gestimmte Gongs (Iowa Thai-Gongs C4–C5, D/`aufnahmen.md:202`) sind nicht vorgesehen.
- **Spielweisen gebaut:** Stärke 0…1 → Auftreffgeschwindigkeit geometrisch zwischen `tempoPp` und `tempoFf`
  (V/`Becken.cpp:268-269`); Schlagstelle `Flaeche` r = 0,6 a, `Kuppe` r = 0,15 a, `Rim` r = 0,95 a
  (V/`Becken.hpp:60-65`, `Becken.cpp:248`) — „Kuppe“ ist auf der flachen Platte nur ein Ort, keine Geometrie;
  **Choke** ab `chokeAbS`, Dämpfung aller Moden in `chokeS` = 50 ms auf 6,9/`chokeS` (V/`Becken.cpp:327-328`);
  **Hi-Hat-Öffnung** als zusätzliche Dämpfung (1 − Öffnung)·80 1/s auf allen Moden (V/`Becken.cpp:258`).
- **Nicht gebaut:** Wirbel (Becken- und Tamtam-Wirbel; geteilt mit Klasse 5 F-4, D/`offene-fragen.md:7-10`), Bogen,
  Schlägel- gegen Stockwirbel, Hi-Hat-Fuß (*chick*, *splash*; F-3 a verlangt sie, D/`offene-fragen.md:81-84`), Kontakt
  der Hi-Hat-Schalen (V/`Becken.hpp:19-20`), Abschneide-Gruppe im Kit (F-3 a), sin-Familie der Moden
  (D/`modell.md:24`).

## 2. Rechengesetz der Vorlage

**Platte** (V/`Becken.hpp:7-11`, `Becken.cpp:134-237`): geometrisch nichtlinear nach **von Kármán**, modal, eigene
Herleitung „nach Touzé, Thomas & Chaigne — nur Bericht“. Transversale Moden der freien Kreisplatte
W = J_m(λρ) + C·I_m(λρ) aus M_r = V_r = 0 (`freiDet`, `Becken.cpp:31-42`), Nullstellen per Raster 0,01 und Halbierung
(`:51-79`), normiert ∫W² dA = 1 mit Gauß–Legendre 120 Punkte (`:147-156`), nur die **cos-Familie** und ohne
Starrkörpermoden (`Becken.hpp:107`). Ebene Spannung über **Airy-Funktionen eingespannt** Φ = J_m(ζρ) − J_m(ζ)/I_m(ζ)·I_m(ζρ)
(`klemmDet`, `:45-48`; `:182-202`), m = 0 … 2·m_max, die `spannungsModen` kleinsten ζ (Vorgabe 60, in `cymbal()` 50:
`Becken.hpp:77`, `Defaults.cpp:162`). Kopplung H^n_pq = ∫Φ_n·L(W_p,W_q) dA, Winkel geschlossen (Auswahl
m_n = m_p ± m_q, `:217`), radial Gauß–Legendre 160 Punkte (`:187-233`), Einträge unter 10⁻⁹ des größten verworfen
(`:234-235`). Bewegung: q̈ + 2σq̇ + ω²q = −E/(2ρ)·Σ ζ⁻⁴ η_n (H^n q) + p/(ρh), Potential V = E/(8ρa⁶)·Σ η̂²/ζ̂⁴
(`Becken.hpp:10-11`, `Becken.cpp:263-264`). Bandgrenze: nur Moden bis `toHz` (`:169-172`) — **darüber gibt es keine
Mode, weder linear noch nichtlinear** (D/`offen.md:63`: „fehlt“). Moden/Kopplungen: Tamtam 82/16 376, Gong 43/5 430,
Crash 123/30 868, Splash 61/9 945, Ride 106/24 457 (D/`modell.md:33`).

**Zeitschritt** (V/`Becken.cpp:276-376`): **SAV** (Bilbao, Ducceschi & Zama, „nur Bericht“, `Becken.hpp:13-16`):
ψ = √(2V + ε), ε = 10⁻³⁰ (`:267, :319`), Rang-1-System mit Sherman–Morrison je Takt (`:329-348`), lineare Teile mit
exakter Frequenz 2(1 − cos ωΔt)/Δt² (`:256`). Je Takt zwei Schleifen über alle Kopplungen (η: `:303`; ∇V: `:308-318`).

**Anregung** (V/`Becken.cpp:278-300`): Kopf mit Masse und **Hertz-Kontakt F = Q0·δ^p, explizit, im Takt der Ausgabe
ohne Überabtastung**, ohne Hysterese; endet, wenn der Kopf sich löst. Die Kraft wirkt nur an einem Punkt (r0, θ = 0)
über `wSchlag` (`:260, :334`). Q0 in **N/m^p** (`Becken.hpp:79`) — LumiViz' `ImpulseExciter::q0` ist in **N/mm^p**
(`projects/libs/InstrumentCore/include/InstrumentCore/Modal.hpp:136`): Falle bei der Übernahme.

**Dämpfung** (V/`Becken.cpp:257`): σ_k = ξ_k·ω_k mit ξ = 8·10⁻³·ω^−0,4 — das gemessene Gesetz einer **Stahlplatte
h = 0,5 mm** (Humbert, wiedergegeben in DAFx-15 Abb. 4, D/`recherche/…physik_rechenverfahren.md:100-104`), hier auf
Bronze 0,7–2 mm übertragen ohne Beleg. Dazu Choke und Hi-Hat als modenunabhängige Zusatzdämpfung (s. §1).

**Abstrahlung / Ausgang** (V/`Becken.cpp:251, 259-261, 346`): **keine Abstrahlung** — Ausgang ist die Beschleunigung
(zweite Differenz von q) gemittelt über drei Plattenpunkte (ρ = 0,3/0,55/0,85, θ = 0,4/1,3/2,4 rad), mono; normiert so,
dass ff in den ersten 125 ms die Spitze 0,5 hat (V/`Defaults.cpp:142-152`); 5 ms Ausblende am Ende (`Becken.cpp:377-384`).
D/`offen.md:64`: „vereinfacht … Abstrahlung je Mode“ offen.

**Randbedingung** (eigene Beobachtung): die Platte ist überall frei, auch in der Mitte. Ein echtes Becken sitzt mit
Loch und Filz auf dem Ständer, ein Gong hängt an einer Schnur. Weder Loch noch Halt sind gebaut; die IC-Doku nennt das
nicht (in `ic/` nach „Loch“, „Ständer“ nicht gesucht — **nicht geprüft**).

**Vorgaben und Belegkraft** (V/`Defaults.cpp:3-4`, D/`modell.md:28-34`, D/`modell-entwurf.md:123-134`):

| Größe | Wert | Belegkraft laut Code/Doku |
|---|---|---|
| E, ρ | 110 GPa, 8860 kg/m³ | *nur Bericht*, „Rechenwerte ohne Herkunft“ (Sekiguchi & Samejima 2023 Tab. 1) |
| ν | **0,3** (V/`Becken.hpp:75`, „offen“) | dieselbe Tabelle nennt **0,33** (D/`recherche/…:83-86`) — Abweichung ohne Begründung; der Leissa-Test rechnet mit 0,33 (V/`test_becken.cpp:38`) |
| Durchmesser | 10–28″ | *Händler* / Iowa |
| Dicke | 0,7–2,0 mm | **offen** (einziger Beleg: Brezas 2023, 8″-Messingbecken 1,2–1,4 mm, *nur Bericht*) |
| Form (Kuppe, Wölbung, Verjüngung, Krempe) | flach | **nicht gebaut** (F-5 a: an Iowa zu setzen) |
| Dämpfung | Humbert-Gesetz | *nur Bericht*, Stahl 0,5 mm |
| Schlägel/Stock | s. §1 | **offen**, an DAFx-15-Modellwerte 100–300 N, 0,8–1 ms gesetzt |
| Choke 50 ms, Hi-Hat 80/s | — | **offen**, keine Messung |
| `toHz` 1,2–3 kHz | — | Kostenwahl (D/`modell.md:23`) |

## 3. Tests der Vorlage und was die IC-Doku offen nennt

`test_becken.cpp` (6 Fälle laut D/`modell.md:4`, gezählt 6):

| Fall | prüft | prüft nicht |
|---|---|---|
| Leissa (`:36-46`) | λ² der ersten vier Moden der freien Platte ±0,5 % bei ν = 0,33 | Moden mit ν der Vorgaben; Normierung; Moden oberhalb λ = 6 |
| SAV-Energie (`:48-58`) | relative Energieabweichung < 10⁻⁹ **ohne Dämpfung**, Crash ff, erst ab Ende des Kontakts | den Kontakt selbst (explizit, nicht in der Energiebilanz); Konvergenz in `spannungsModen` und `toHz` |
| Aufblühen (`:60-80`) | Anteil > 1 kHz: ff[150 ms] > 3·pp[150 ms], ff[100 ms] > ff[0], pp fällt; Kontakt 0,3–3 ms, Kraft < 1500 N | Zeit der Front, Abschneidefrequenz, Vergleich mit einer Aufnahme; Doku: ff nur 0,31 → 0,35 in 150 ms (D/`modell.md:42`). Kraft 563 N liegt über den 100–300 N der Quelle, die Schwelle 1500 N lässt das zu (D/`offen.md:67`) |
| Choke, Hi-Hat, Stellen (`:82-108`) | Energie nach Choke < 10 %; geschlossen < 20 % von offen; Kuppe/Rand **ungleich** Fläche | Abklingzeiten gegen Messung; ob die Stellen hörbar/richtig verschieden klingen |
| alle klingen (`:110-124`) | rms(ff) > rms(pp) > 0 für fünf Instrumente (Crash, Hi-Hat nicht in der Liste) | Lautheit über die Stärke, kein NaN über lange Dauer, keine Lautheitsspanne zwischen Instrumenten |
| Determinismus, Abdruck, Rechenzeit (`:126-143`) | zwei Threads gleich; Abdruck `becken_Crash_e80`; Rechenzeit < 10× Echtzeit (nur Crash, 0,5 s) | Abdruck unter MSVC/clang-cl (IC: „gcc = clang“, Linux, D/`modell.md:45`) |

Gar nicht geprüft: Gleiten des Gongs („aus dem Modell, **nicht geprüft**“, D/`offen.md:60`), Klang länger als 0,4 s
(der längste Testlauf: 19 200 Takte = 0,4 s), Tamtam/Gong in Dauer 5–10 s, Spektrum über `toHz`, jeder Vergleich mit
einer Aufnahme (M1–M7 des Messplans: kein Lauf, D/`messplan.md:231-239`). Hörproben: 44 WAVs, „Gehört: noch nicht
(L5)“ (D/`modell.md:50-51`; Index `docs/archiv/Index_hoerproben.md:40`: `IC/06_becken_gong` 44 Dateien, „offen“).

Von der IC-Doku selbst als offen, angenommen oder fehlerhaft genannt (D/`offen.md:57-71`, D/`modell.md:22-24`):
Form nicht gebaut; Gleiten ungeprüft; Dicken offen; B20 ohne Herkunft; **Bandbreite über `toHz` fehlt**; Ausgang
vereinfacht; Dämpfung nur Plattengesetz; Schlägel offen; Kraft 563 N gegen 100–300 N als Befund; Hi-Hat-Kontakt nicht
gebaut (Sekiguchi & Samejima: numerisch divergent); Choke 50 ms ohne Messung; sin-Familie fehlt. D/`messplan.md:279`:
aufgespaltene Modenpaare „nicht prüfbar“, weil im Modell kein Parameter sie trägt.

## 4. Rechenzeit

- Vorlage: Grenze **10× Echtzeit, vorab** (F-1 a; V/`test_becken.cpp:126, 142`). Gemessen in IC (Cloud, Maschine nicht
  genannt): Crash 6,3×, Tamtam 3,5×, Gong 1,1× Echtzeit (D/`modell.md:46`; D/`offen.md:71`: „1–7 × … ok für vorab“).
  Der Aufwand je Takt wächst mit der Zahl der Kopplungen (zwei Schleifen, V/`Becken.cpp:303, 308`), die Kopplungen
  wachsen etwa mit dem Quadrat der Modenzahl (D/`modell.md:23`). Rüstzeit (`prepare`, `normalize` mit 125 ms ff-Ton)
  ist nicht gemessen — **nicht geprüft**.
- LumiViz: IK2-6 a setzt 4,6 % der Echtzeit für Kerne, nimmt Becken aber ausdrücklich aus: „Becken (10 × vorab)
  bekommen ihre Grenze mit ihren Klassen“ (`docs/audio/Instrumente_IC_Konzept.md:212-217`; Tabelle `:344`: „Becken 1–7 ×
  Echtzeit, live unmöglich“). Die Lücke zur Kerngrenze ist Faktor rund 25 (Gong) bis 140 (Crash). Eine Grenze für
  Klasse 6 ist **nicht entschieden**.
- Literatur in der IC-Doku: FD-Platte in C++ 0,15–0,99 s je s Klang für 0,03–0,06 m² Stahl 0,5 mm (DAFx23 Tab. 1,
  nachgelesen), Rechenzeit „tracks the total surface area“; ein 40-cm-Becken hat ≈ 0,126 m², ein 28″-Tamtam mehr
  (D/`recherche/…:171, 187-190`); Schale 1–160 s je s in MATLAB (Bilbao 2010, D/`modell-entwurf.md:93-99`).
- Folge für die App (Einschätzung): jeder Schritt mit eigener Stärkestufe, Stelle, Choke-Länge oder Öffnung ist ein
  eigener Ton im Tonspeicher; ein Tamtam von 10 s bei 3,5× sind rund 35 s je Ton auf einem Kern. Das trifft LS1 a /
  LS2 a (Loop spielt nach geschätzter Rechenzeit) und Freeze. Die Kosten der Bandbreite über 3 kHz sind nicht
  enthalten — mit `toHz` 10 kHz wüchse die Modenzahl etwa linear in f (Platte), die Kopplungen quadratisch
  (Vermutung, nicht gerechnet).

## 5. Was LumiViz schon hat

| Baustein | Pfad | nutzbar für |
|---|---|---|
| Stoß mit Überabtastung, Stulov-Hysterese, Hunt-Crossley | `projects/libs/InstrumentCore/include/InstrumentCore/Modal.hpp:132-158` (`ImpulseExciter`, `applyImpulse`) | Schlägel/Stock statt des expliziten Hertz-Kontakts der Vorlage; aber `applyImpulse` arbeitet auf einer **linearen** `ModalBank` — für die von-Kármán-Kopplung braucht es einen eigenen Kontakt im SAV-Takt. Lehre aus Klasse 1: der Kontakt konvergiert erst mit Überabtastung (CLAUDE.md, S186/S187) |
| Kreismoden mit Bessel-Basis, Luftlast und Abstrahlung im Wellenzahlraum | `projects/libs/InstrumentModels/include/InstrumentModels/common/Membrane.hpp:9-16` | Abstrahlung je Plattenmode (Hankel-Transformierte von W) statt Beschleunigung an drei Punkten |
| Trommel: Fernfeld je Mode unter 45°, statistischer Teil über `toHz`, Gleiten aus der Energie, Wirbel | `…/InstrumentModels/trommel/Trommel.hpp:8-19, 51-77`; Kern `…/src/trommel/TrommelKern.cpp:183-184` (`rollRate`, `bounces`) | Ausgang, Band über `toHz`, Wirbel und Tamtam-Swell, Spielweisen am Schritt |
| Balken, Reibung (Bogen), Modalresonator, Polbank | `…/gemeinsam/Balken.hpp`, `Friction.hpp`, `ModalResonator.hpp`, `Polbank.hpp` | Bogen am Becken (Iowa `bow`) über `Reibung` — nicht geprüft, ob übertragbar |
| AVX und Skalarprodukt mit festen Teilsummen | `…/gemeinsam/Avx.hpp`, `DotProduct.hpp` (S270, bitgleich skalar/AVX) | die zwei Schleifen über die Kopplungen je Takt; Bestimmtheit nach F-2 a |
| Eigenzerlegung, Fft, Kurve, Pool, Prüfsumme, Tonkern, Parametertafel | `projects/libs/InstrumentCore/include/InstrumentCore/` | Rahmen eines Kerns `cymbal` o. ä. |
| FE-Platte Reissner–Mindlin, **Dicke je Punkt**, Auflager inkl. `Free` | `projects/libs/InstrumentBody/include/InstrumentBody/Plate.hpp:1-30, 443-450`; Eigenlöser `EigenSolver.hpp`/`EigenSolverSpectra.hpp`; Rayleigh-Abstrahlung `Evaluation.hpp:4, 20` | lineare Moden einer **verjüngten** Platte (Taper, Nguyen & Touzé) und Prüfung der Bessel-Moden; **eben** — Wölbung/Kuppe trägt sie nicht, die Airy-Kopplung für beliebige Form auch nicht |
| Messkette | `projects/libs/InstrumentMeasure/include/InstrumentMeasure/` (`Teiltonmessung`, `Bausteine` B1–B8, `Set`, `LevenbergMarquardt`, `Kurvenabstand`, `HearingThresholds`, `Probe`, `Dynamics`), Lautheit in `AudioCore` | Messplan M1 (Moden der leisen Schläge), M2 (T60 je Band), M3 (Band über der Zeit), Setzen an Iowa (F-5 a) |
| Kit und Rollen | `projects/apps/LumiViz/src/loop/DrumKit.cpp:132-138` (`hat`, `open hat`, `ride`, `crash`); `asset/loop/kits/modelled_drums.lvkit` nur Klasse 5 (TM3 a: „mit Klasse 6 kommen die Becken in dieses Kit“, Konzept `:658-661`); Spielweisen `stroke`/`roll` an Kit-Rolle und Drum-Spur (`.lvkit` Fassung 2, `.lvloop` 18, Konzept `:650-655`) | Kuppe/Fläche/Rand als `stroke`, Wirbel als `roll`; Hi-Hat-Öffnung als neuer Wert (F-3 a) |
| Heutige Becken-Klänge | `asset/loop/instruments/drum_crash.lvinst`, `drum_ride.lvinst`, `drum_hat_closed/open/shake.lvinst`; Samples `asset/loop/samples/crocell_*`, `drs_*` (China, Crash, Ride, Splash, Hat) | Vergleich und Rückfall |
| Abschneide-Gruppe / Choke-Länge am Drum-Schritt | in `include/loop`, `src/loop` kein Treffer für „choke“/„Abschneide-Gruppe“ (nur `PedalPlan.hpp:25` zum Selbstabschneiden) — **nur per Suche, nicht vollständig geprüft** | fehlt vermutlich; F-3 a und F-4 a brauchen sie |

## 6. Quellen

**Im Repo unter `becken-gong/`:** `README.md`, `ic/` (README, aufnahmen, messplan, modell-entwurf, modell, offen,
offene-fragen, quellen, `recherche/2026-10-26_physik_rechenverfahren.md`). Dazu die gemeinsamen Berichte der Klassen 5
und 6 unter `membran/ic/recherche/2026-10-26_spielweisen_schlagwerk.md` (Hi-Hat Q5, Chaigne Q6, Legge Q7, Nguyen Q8;
„Beckenwirbel mit Schlägeln: keine Messung gefunden“, `:176`) und `…_aufnahmen_schlagwerk.md`. Kein `recherche/`
unter `becken-gong/` selbst, kein Bericht der Research-Werkbank.

**Externe Ablage fremder Dokumente:** `docs/archiv/Index_quellen.md` hat **keinen Ordner `becken-gong`** (Ordner
`:17-344` Systemplatte, `:386-713` Wechselplatte). Die Suche nach Becken, cymbal, gong, tam, Chaigne, Ducceschi, Touzé,
Rossing, Fletcher, Bilbao, Sekiguchi, Brezas, Legge, Jossic, Humbert trifft nur Arbeiten anderer Klassen (Saite, Rohr,
Klavier; z. B. `:28, :60, :162-168, :211`). Der Verweis `README.md:12` auf `…\cmake\quellen\becken-gong\` zeigt auf einen
Ordner, den der Index nicht kennt. D/`quellen.md:163, 186-188`: „Unter `quellen/` liegt noch keine Datei“; die PDFs lagen
nur im Cache der IC-Sitzung. Frei wären DAFx23 (CC BY 4.0) und SMAC 2013 (CC BY 3.0); die übrigen 13 Einträge sind
„Verweis“, mehrere nur als Abstract gelesen (Fletcher 1985, Humbert 2016, Ducceschi 2014, Fletcher & Bassett), Nguyen &
Touzé 2019 „gesperrt“.

**Externe Ablage Samples:** `docs/archiv/Index_samples.md` (Stand 2026-12-11) nennt für die Klasse nur `DrumGizmo`
(121 Dateien, 452 MB, Unterordner CrocellKit 50, DRSKit 68, `:29, :57-60`) — ein Teil, nicht die Kits mit 2,4–5,6 GB
(D/`aufnahmen.md:210`); ohne HERKUNFT. **Nicht vorhanden:** Iowa MIS Becken/Gong/Tamtam (der Bezug nach F-6 a),
VSCO `varMetal`, VCSL Idiophone, Beijing Opera (Gleiten), Oslo fourMs (Schlagstelle). D/`aufnahmen.md:192`: „Nichts
heruntergeladen“.

**Lücken (Größe ohne Quelle):**
- E-Modul, Dichte, ν von B20 — nur Rechenwerte ohne Herkunft (D/`recherche/…:80-86, 297`).
- Dicke und Dickenprofil, Kuppe, Wölbung echter Crash/Ride/China/Gong/Tamtam — keine Messung (einzige Zahl: 8″-Messing).
- Moden und Dämpfung je Mode eines Crash oder Ride — „nicht gefunden“ (D/`recherche/…:104`, D/`aufnahmen.md:217`).
- Dämpfungsgesetz für Bronze und für die Dicken der Vorgaben — nur Stahl 0,5 mm.
- Schlägel- und Stockgeschwindigkeiten, Kontaktsteife an Becken und Gong — nur Modellwerte DAFx-15
  (`membran/ic/recherche/2026-10-26_spielweisen_schlagwerk.md:134`).
- Choke-Abklingzeit, Hi-Hat-Spalt, Pedalweg, Abschneidezeit, Wirbelrate — keine Messung (dto. `:176, :189, :254-263`).
- Abstrahlung eines Beckens (Richtwirkung, Fernfeld je Mode) — kein Modell, nur Harrison & Hill zur Mikrofonierung.
- Gleiten: Zahl „bis 3 Halbtöne“ nach Fletcher 1985 nur über Chaigne 2005; Fletcher 1985 selbst nicht frei.

## 7. Risiken und offene Fragen für einen Teilplan (nach Gewicht)

1. **Bandbreite.** Die Vorlage rechnet nur bis 1,2–3 kHz; ein Becken hat sein zweites Maximum um 4 kHz und Energie bis
   16 kHz (Fletcher & Bassett 1980, nur Bericht, D/`recherche/…:61-64`). Darüber gibt es heute nichts. Ob ein Crash mit
   `toHz` 2,5 kHz überhaupt wie ein Becken klingt, ist ungehört. Zu klären: nichtlinear bis wohin, darüber linear oder
   statistisch (Trommel hat einen statistischen Teil), und was das an Rechenzeit kostet. **Zuerst am Ton messen:**
   Spektrum (Terzbänder) über die Zeit der Vorlage gegen eine Iowa-Aufnahme desselben Typs.
2. **Form und Material ungemessen, Bezug nicht vorhanden.** Flache Platte, ν abweichend von der eigenen Quelle, Dicken
   geraten, Dämpfung von Stahl. F-5 a will alles an Iowa setzen, aber die Iowa-Aufnahmen liegen nicht in der Ablage und
   die Form (Wölbung) hat im Modell keinen Parameter. Mit Wölbung ändern sich die Moden stark (Chaigne 2005, Brezas
   2023: FEM-Fehler 7–9 % selbst mit Geometrie) und die Airy-Kopplung der flachen Platte gilt nicht mehr (Schale:
   Bilbao 2010, bis 160 s je s). **Zuerst am Ton messen:** tiefe Moden der Vorlage (pp) gegen Iowa pp (M1) — der
   Prüfstein des Messplans (D/`messplan.md:241-242`).
3. **Rechenzeit und Grenze.** 1–7× Echtzeit gegen 4,6 % je Kern; die Grenze der Klasse ist offen (Konzept `:217`). Jede
   Stärke, Stelle, Choke-Länge, Öffnung ist ein eigener vorab gerechneter Ton; Tamtam/Gong klingen 5–10 s. Mehr
   Bandbreite (Risiko 1) oder Schale (Risiko 2) machen es teurer. Zu klären: Grenze je Ton oder je Sekunde, Länge des
   Tons, Wiederverwendung über Stufen. **Messen:** Rechenzeit über den Weg der App unter Release-clang, nach der
   Taktprobe, mit voller Länge.
4. **Kontakt und Stärke.** Expliziter Hertz-Kontakt ohne Überabtastung (Klasse 1 brauchte 32-fach), Kraft ff 563 N
   gegen 100–300 N, Einheiten anders als in `ImpulseExciter`. **Messen:** Kontaktzeit und Kraftspitze gegen Überabtastung
   (Konvergenz), Lautheit über die Stärke.
5. **Bestimmtheit unter Windows.** Die Abdrücke stammen von gcc/clang unter Linux (D/`modell.md:45`); `std::cyl_bessel_j/i`
   kommen unter MSVC und clang-cl aus der MSVC-STL, und die Rechnung ist chaotisch — ein Bitunterschied in den Moden
   führt nach kurzer Zeit zu einem anderen Verlauf (Vermutung, nicht gemessen). F-2 a verlangt feste Regeln je Build und
   Statistik-Tests; LumiViz braucht `/clang:-ffp-contract=off` (CLAUDE.md, S189). Ein Beleg „Bit für Bit wie IC“
   wie in 34j/34k/34m geht hier nur gegen einen unter MSVC neu geschriebenen IC-Abdruck.
6. **Symmetrie und Chaos.** Nur cos-Moden, ideal runde Platte: echte Zwillingsmoden sind verstimmt (Tamtam,
   Chaigne 2005), die Symmetriebrechung fehlt; ob die Kaskade ohne sie richtig entsteht, ist unbekannt (Vermutung).
7. **Rand/Halt.** Freie Platte ohne Mittelloch und Ständer (Becken) bzw. Aufhängung (Gong) — wirkt vermutlich auf die
   tiefen Moden m = 0, 1 (Vermutung, nicht in der IC-Doku).
8. **Gleiten des Gongs** ungeprüft; die flache Platte gleitet abwärts, kleine gewölbte Gongs aufwärts — mit flacher
   Platte nur eine Richtung. **Messen:** Frequenz der stärksten Mode in 100–300 ms gegen Beijing Opera (M5) —
   Aufnahmen fehlen.
9. **Hi-Hat** nur als Dämpfung; Schalenkontakt numerisch ungelöst (Sekiguchi & Samejima). Halboffen und Chick sind mit
   80/s gleichmäßig nicht abzubilden (Einschätzung).
10. **App-Seite.** Noten-Zusammenfall Tamtam/Gong/China auf 52; Choke als Länge am Drum-Schritt, Hi-Hat-Öffnung,
    Abschneide-Gruppe und Wirbel für Becken sind in der App nicht vorhanden (Suche, nicht vollständig geprüft).
11. **Lautheit über die Stärke und zwischen Instrumenten** — die Vorlage normiert nur auf die Spitze 0,5 bei ff
    (V/`Defaults.cpp:149-151`); ein Wächter wie LP3 a hat für unbestimmte Tonhöhe keinen „Umfang“. Zu klären: was die
    Zielgröße der Lautheit für Klasse 6 ist.

**Erste Messungen am Ton (Vorschlag, vor dem Teilplan):** (a) die Vorlage unter MSVC und clang-cl bauen, je Instrument
pp/mf/ff 5 s (Tamtam 10 s) rechnen — NaN, Energie, Rechenzeit, Kontaktkonvergenz; (b) Terzspektrum über der Zeit und
tiefe Moden gegen Iowa (nach Download und Freigabe); (c) Hörproben IC/06 (44 WAVs) hören lassen.
