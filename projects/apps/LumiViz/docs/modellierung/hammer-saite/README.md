# Hammer-Saite (Flügel, Klavier)

## Entscheide (SSOT)
`docs/audio/Spielweisen_Konzept.md` §4 „Familie Hammer-Saite“: Zielbild (S141), BL1 a/BL2 a (Beispiel-Loops),
HS1 a/HS2 a (modal, Teilschritte 31a–31h), HA1 a–HA4 a (Kurven, Schicht, Anschlag, Keyboard), HK1 a/HK2 a
(Glättung, Anschlagstufe), HT1 a–HT7 a (Saitendaten, Hammer, Chor, Winkel am Steg, Auskunft, Stufen, Boden), KB1 a
(gemeinsame Grundlage für Körper), Wunsch „Deluxe“, BM1 a (Moden des Bodens gerechnet, Konstruktion als Datei).

## Eigene Ausarbeitungen
- [modell.md](modell.md) — das gebaute Modell (Stand 31h, S304): Saite, Hammer, Chor (Herleitung), Una corda,
  Längsschwingung, Dämpfer, Resonanzboden, Mitschwingen, Geräusche, Anschlagstufe, Größen und ihre Herkunft. Der Code ist
  der Kern `hammerString` in `InstrumentModels` (34d, Modul-Doku `InstrumentModels.md`); die Entscheide dazu in `audio/Spielweisen_Konzept.md` §4 und `audio/Instrumente_IC_Konzept.md` §6.
- [messplan.md](messplan.md) — wie Messungen das Modell absichern sollen.
- [klasse1_ohne_fluegel.md](klasse1_ohne_fluegel.md) — Stufe 34i (S181): Upright, Honky-tonk, CP-70 auf dem Kern des
  Flügels, das Clavinet auf `struckString`; Prüfung, Befunde, Rechenzeit (ausgesetzt), offen (Körper des Upright).
- [2026-12-23_S307_daempfer_je_teilton_und_una_corda.md](2026-12-23_S307_daempfer_je_teilton_und_una_corda.md) — Dämpfer nach der
  Schwingung unter dem Filz: gebaut, gemessen, verworfen (FW3 b); warum Una corda im Diskant heller macht.
- [proben/](proben/README.md) — Berichte der Proben und Gegenproben je Lauf (PB1 a, ab S155: Probe 7.5.4, Zeit je
  Phase, Sprünge je Kurve); zuletzt [Wartezeit und Rechenzeit, S304](proben/2026-12-22_S304_wartezeit_rechenzeit.md).

## Recherchen
| Datei | Thema |
|---|---|
| — (im Konzept §4.1, S145) | Quellen der Noten für die Beispiel-Loops (Mutopia, Polona, IMSLP); Literatur zu den Rechenverfahren — die Berichte der Agenten aus S145 sind nicht abgelegt worden |
| — (im Konzept §4.1, S146) | Vorgaben zu 31a: Stulov & Kartofelev 2009, Rigaud et al. 2011, Hammergeschwindigkeit, `undampedFrom` |
| — (im Konzept §4.1, S146) | Bank 2010 im Volltext; Saitendaten Chabassier 2013 Tab. III und RT-0425 Anhang A; Chor (Bank 2006 Kap. 4.2); Längskraft am Steg (Chabassier Gl. 21) |
| [recherche/2026-10-28_S157_verzierungen_chopin.md](recherche/2026-10-28_S157_verzierungen_chopin.md) | Verzierungen bei Chopin (Triller, Vorschläge, Pralltriller, Fiorituren) für die Übertragung der Nocturne Op. 9 Nr. 2 (31d-9, N6 a); Bericht eines Agenten |
| [recherche/2026-10-23_S146_resonanzboden_geometrie_holz.md](recherche/2026-10-23_S146_resonanzboden_geometrie_holz.md) | Boden: Geometrie und Holzwerte |
| [recherche/2026-10-23_S146_resonanzboden_mobilitaet_moden.md](recherche/2026-10-23_S146_resonanzboden_mobilitaet_moden.md) | Boden: gemessene Mobilität, Moden, Dämpfung |
| [recherche/2026-10-23_S146_resonanzboden_abstrahlung.md](recherche/2026-10-23_S146_resonanzboden_abstrahlung.md) | Boden: Abstrahlung (Rayleigh, Koinzidenz, modal) |
| [recherche/2026-10-23_S148_salamander_mikrofone.md](recherche/2026-10-23_S148_salamander_mikrofone.md) | Lage der Mikrofone von *Salamander* (für BM6-1) |
| [recherche/2026-10-23_S146_resonanzboden_numerik.md](recherche/2026-10-23_S146_resonanzboden_numerik.md) | Boden: Moden numerisch vorab (FEM, MAESSTRO, Trévisan) |
| [recherche/2026-10-23_S146_resonanzboden_syntheseverfahren.md](recherche/2026-10-23_S146_resonanzboden_syntheseverfahren.md) | Boden: Verfahren der Synthese und ihre Kosten (Faltung, parallele Filter, Pianoteq) |
| [recherche/2026-10-23_S147_rt0425_netzdatei.md](recherche/2026-10-23_S147_rt0425_netzdatei.md) | Netzdatei zu RT-0425 (Steinway D): nicht erreichbar, Reichweite der Suche |
| [recherche/2026-11-09_S181_upright_boden_bauplan.md](recherche/2026-11-09_S181_upright_boden_bauplan.md) | Upright-Boden mit Maßen für einen Bauplan (34i, KL3-1 a): kein frei lesbarer, vollständiger Satz; Xiao et al. 2026 (Rippen), Nakamura 1993 (Hüllmaße); Trévisan 2016/2017 und Chaigne 2010 (P131) auf HAL nur von Hand erreichbar |
| siehe auch `../koerper/recherche/` | gemeinsame Grundlage für Körper, offene Messdaten |

## Notizen
- `welcher komponist ist ideal für ein Flügel tet.txt` — Patriks Notiz, Quelle des Wunsches BL (Angaben zu
  Lizenzen ungeprüft).

## Quellen (nur lokal, `…\cmake\quellen\hammer-saite\`, seit S182; Index `../../archiv/Index_quellen.md`)
Bank, Zambon & Fontana 2010 (TASLP); Bank 2000 (MSc), 2006 (PhD); Stulov & Kartofelev 2009; Rigaud, David & Daudet
2011; Chabassier, Joly & Chaigne 2013 (JASA, Fassung der Autoren); Chabassier & Duruflé 2012 (RT-0425);
Chabassier, Duruflé & Joly 2015 (Teil 2); Chaigne, Chabassier & Duruflé 2015 (Vienna Talk); Zambon, Lehtonen & Bank
2008; Gabrielli, Zambon & Fontana 2015; Ege, Boutillon & Rébillat 2013; Boutillon & Ege 2013; Ege & Boutillon 2012
(1212.3068, 1210.5688, 1210.5109); Boutillon, Ege & Paulello 2012; Chaigne, Cotté & Viggiano 2013; Corradi et al. 2017
(Preprint); Plath 2019 (Diss.); Elie, Cotté & Boutillon 2022 (MAESSTRO).
Noch nicht hier: die *Salamander*-Sammlung (CC BY 3.0, rund 1,3 GB) — Download mit Freigabe (HT7 a).

## Aus InstrumentsCalculation (S182)

- [ic/](ic/) — die Vorarbeiten aus IC zu Klasse 1 (Modellentwurf, Messplan, offene Fragen; dazu der Bericht zu Moden und Waveguides der Saite, Klassen 1–3) (Auflösung von IC, AU1 a / AU1-1 a): Wortlaut unverändert, nur die Links gerichtet.
