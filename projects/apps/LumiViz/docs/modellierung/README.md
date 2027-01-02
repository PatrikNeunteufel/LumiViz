# Modellierung von Instrumenten — Recherchen, Modelle, Messpläne

> **Seit:** Session 146 (2026-10-23), auf Wunsch Patrik. **Zweck:** alles, was zur physikalischen Modellierung eines
> Instruments erarbeitet wird, an einem Ort — nach Instrumentenklasse geordnet. Die **Entscheide** stehen weiter in
> den Konzepten unter `docs/audio/` (`Saiten_Konzept.md`, `Spielweisen_Konzept.md`); hier steht, **woraus** sie
> entstanden sind und **was** gerechnet wird.

## Aufbau je Klasse

```
modellierung/<klasse>/
  README.md        Inhaltsverzeichnis: Konzept-Abschnitte, Recherchen, Modell, Messplan, Quellen
  modell.md        eigene Ausarbeitung: was LumiViz rechnet, Gleichungen, Herkunft jeder Größe
  messplan.md      wie Messungen das Modell absichern sollen (auch als Forschungsauftrag zu vergeben)
  recherche/       Berichte von Recherchen, je Datei eine — Datum_Session_Thema.md, unverändert übernommen,
                   mit Kopf: Auftrag, Kennzeichnung, was selbst nachgelesen ist, wohin es eingeflossen ist
  (kein quellen/)  fremde Arbeiten liegen seit S182 außerhalb des Repos (siehe Regeln)
```

## Regeln

- **Belegkraft kennzeichnen:** ein Bericht eines Agenten ist kein Beleg; was davon in ein Konzept geht, wird dort
  als „nachgelesen“ (selbst im Volltext geprüft) oder „nur Bericht“ geführt (globale Regel *Netzabrufe*).
- **Fremde PDFs nicht ins Repo** — auch nicht, wenn sie frei abrufbar sind; die Lizenz steht in der Recherche.
  Ablage seit S182 (Auflösung von IC, U1) unter `…\cmake\quellen\<thema>\`, Thema wie der Ordner hier, Dateiname
  Autoren_Jahr_Titel_Ort.pdf; archiviert auf der Wechselplatte, Index `../archiv/Index_quellen.md`. **Ein Pfad
  `quellen/<datei>` oder `../quellen/<datei>` in einem älteren Bericht meint diese Ablage** (die Berichte bleiben
  unverändert; woher jede Datei kam: `…\cmake\quellen\UMZUG_S182.tsv`). Eigene Ausarbeitungen und Berichte
  (mit kurzen Zitaten) werden versioniert.
- **Eine Aussage an einer Stelle:** Entscheide im Konzept, Herleitungen und Modell hier, je mit Verweis.

## Klassen

| Klasse | Instrumente | Stand |
|---|---|---|
| [hammer-saite](hammer-saite/README.md) | Flügel, Upright, Honky-tonk, CP-70 (Klasse 1, Kern `hammerString`); Clavinet (Kern `struckString`) | S181: gebaut (Flügel 31–31d, Kern 34d, die übrigen 34i); Hammer nach Kartofelev & Stulov 2014 (HS-3 a, S187); der Flügel an *Salamander* gesetzt, HS-4 (Helligkeit im Diskant) ruht |
| [koerper](koerper/README.md) | gemeinsame Grundlage für Körper aller Instrumente (KB1 a) | Recherche, Entscheid KB1 a |
| [gezupfte-saite](gezupfte-saite/README.md) | Cembalo, Harfe, Gitarre, Laute, Oud (Klasse 2, Kern `pluckedString`); Gitarre, Bass, Ukulele, Violine gezupft (Saiten der App) | S244: Kern gebaut (34k); Saiten der App seit S132 |
| [platte-stab](platte-stab/README.md) | Marimba, Xylophon, Vibraphon, Glockenspiel, Röhrenglocken, Celesta, Kalimba, zwei elektrische Klaviere (Klasse 4, Kern `bar`) | S178: gebaut (34g); Wurlitzer und Kalimba seit S183 mit Vorgaben je Taste (LP2 b), ungemessen |
| [membran](membran/README.md) | Trommeln, Pauke, Tabla, Conga, Bongo (Klasse 5, Kern `membrane`) | S179: gebaut (34h), Spielweisen über `coreTracks`, Kit `modelled_drums`, ungemessen |
| [bogen-saite](bogen-saite/README.md) | Violine, Viola, Cello, Kontrabass und Ensembles (Klasse 3, Kern `bowedString`) | S323: gebaut, Stufe 36 erledigt, nicht gehört; der Kontrabass nur lokal |
| [becken-gong](becken-gong/README.md) | Becken und Gong (Klasse 6) | S182: Vorarbeiten aus IC unter `ic/`, ohne Stufe, kein Kern |
| [lippe-rohr](lippe-rohr/README.md) | Posaune, Trompete, Alphorn (Klasse 7, Kern `lipReed`) | S298: gebaut (34m), Rechenfassung 4, ungemessen |
| [rohrblatt-rohr](rohrblatt-rohr/README.md) | Klarinette, Sopran-, Alt- und Tenorsaxophon, Oboe, Fagott (Klasse 8, Kern `reedPipe`) | S326: gebaut, Stufe 37 erledigt, nicht gehört |
| [luftstrahl-rohr](luftstrahl-rohr/README.md) | Blockflöte, Querflöte, Altflöte, Shakuhachi, Labialpfeife (Klasse 9) | S331: Stufe 38 in Arbeit, Kern `jetPipe`, vier Instrumente (38-9) |
| [zunge](zunge/README.md) | Akkordeon, Harmonium, Melodica, Mundharmonika (Klasse 10, Kern `freeReed`) | S192: gebaut (34j), ungemessen |
| [tonrad](tonrad/README.md) | Tonrad (Klasse 11) | S182: Vorarbeiten aus IC unter `ic/`, ohne Stufe, kein Kern |
| [rohr](rohr/README.md) | gemeinsames Rohrmodell der Klassen 7, 8, 9 | S182: aus IC `gemeinsam/` |
| [messung](messung/README.md) | Messkette und Hörschwellen für alle Klassen | S182: aus IC `gemeinsam/` |
| [gemeinsam](gemeinsam/README.md) | was zu keiner Klasse gehört (Klasse 0) | S182: aus IC `gemeinsam/` |
| [wave-clips](wave-clips/) | Tondateien im Loop: Dehnen, Tonhöhe (pYIN), Autotune (Stufe 15) | S171: gebaut; Recherchen und Proben ohne eigenes README |
| [anbindung-ic](anbindung-ic/README.md) | Anbindung der Rechenkerne aus `InstrumentsCalculation` (alle Klassen; kein Klassenordner) | S172: Architektur-Vergleich, Plugin-Recherche (CLAP/VST3), Messung unter Windows-clang; Entscheide in `audio/Instrumente_IC_Konzept.md` |
