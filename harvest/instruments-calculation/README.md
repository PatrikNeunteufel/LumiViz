# harvest/instruments-calculation — der Code von InstrumentsCalculation als Vorlage

> **Seit:** S182 (2026-11-09), Auflösung von InstrumentsCalculation (IC), Entscheid Patrik AU2 a; Plan
> `projects/apps/LumiViz/docs/modellierung/anbindung-ic/Aufloesung_IC_Plan.md` (U5).
> **Stand:** IC `rechnung/` am Commit `4409088` (2026-11-09), 125 Dateien, Byte für Byte; ohne `externals/` (doctest und
> pocketfft hat LumiViz selbst, pocketfft gepinnt `4d865cb`).
> **Wird nicht gebaut:** kein `Source.cmake` und keine `Solution.json` zeigt hierher. Das `CMakeLists.txt` darin ist das
> von IC und bleibt nur zum Nachlesen.

## Wozu

Vorlage für die Klassen, die LumiViz noch nicht rechnet (Klassen 6, 9, 11, Stufen 38 bis 40), und Beleg, woraus die übernommenen Kerne stammen. Die Doku dazu liegt unter
`projects/apps/LumiViz/docs/modellierung/<klasse>/ic/`, die Abdrücke unter `rechnung/werte/` (je Compiler; unter Windows
gilt `abdruck_msvc.txt`, auch für Windows-clang).

**Stand S299 (34l-5):** Stufe 34 ist abgeschlossen. Die Teile der Klassen 1, 4, 5 sind archiviert unter `E:\archive\LumiViz\entfernt\S299_34l-5_harvest_klassen_1_4_5` (25 Dateien, `SHA256SUMS`, `HERKUNFT.md`; zuletzt im Commit `fb88c899`). Was hier bleibt, ist die Vorlage der Klassen 3, 6, 8, 9, 11 mit allem, was sie und die übrigen Werkzeuge einbinden (Hülle der Includes nachgerechnet); `werkzeuge/hoerproben.cpp` und `glaette_ziel.cpp` binden weiter archivierte Klassen ein — der Ordner wird nicht gebaut.

**Regel (seit S274, Patrik):** Ist eine Klasse in LumiViz übernommen und ihr Wächter grün, wird ihr Teil nach
`E:\archive\LumiViz\entfernt\` archiviert (Prüfsummen verglichen) und erst dann hier entfernt; der Commit `4409088` von IC und
dieser Ordner im Git-Verlauf bleiben zusätzlich der Beleg. Ist alles übernommen, entfällt der Ordner.

## Stand je Teil

Belegkraft: aus dem Übernahme-Journal (`docs/modellierung/anbindung-ic/Uebernahme_Journal.md`) und den Namen in den
Bibliotheken, nicht Zeile für Zeile verglichen.

| Teil | in LumiViz | wo |
|---|---|---|
| `klassen/01_hammer_saite` | **übernommen und archiviert** (34d Flügel, 34i Upright, Honky-tonk, CP-70; Kern `struckString` mit Clavinet, Hackbrett, Cimbalom; archiviert S299, 34l-5) | `projects/libs/InstrumentModels/src/hammer/`, `…/saite/` |
| `klassen/02_zupf_saite` | **übernommen und gelöscht** (34k, S244; zuletzt im Commit `0829797b`) | `InstrumentModels/src/zupf/` |
| `klassen/03_bogen_saite` | **nicht übernommen, neu gebaut** (Stufe 36, BO1 a) **und archiviert** (S323; `E:\archive\LumiViz\entfernt\S323_36-12_harvest_klasse3`, zuletzt im Commit `5a5fa21b`) | `projects/libs/InstrumentModels/src/bow/` |
| `klassen/04_platte_stab` | **übernommen und archiviert** (34g; die Steeldrum als Vorgabe ohne Datei; archiviert S299) | `InstrumentModels/src/stab/` |
| `klassen/05_membran` | **übernommen und archiviert** (34h; archiviert S299) | `InstrumentModels/src/trommel/` |
| `klassen/06_becken_gong`, `09_luftstrahl_rohr`, `11_tonrad` | offen (Stufen 40, 38, 39) | — |
| `klassen/07_lippe_rohr` | **übernommen und archiviert** (34m, S298; `E:\archive\LumiViz\entfernt\S298_34m-11_harvest_klasse7`, zuletzt im Commit `bd29255e`) | `InstrumentModels/src/blech/` |
| `klassen/08_rohrblatt_rohr` | **nicht übernommen, neu gebaut** (Stufe 37, RO4 a) **und archiviert** (S326; `E:\archive\LumiViz\entfernt\S326_37-11_harvest_klasse8`, zuletzt im Commit `8d0550b5`) | `projects/libs/InstrumentModels/src/woodwind/` |
| `klassen/10_zunge` | **übernommen und gelöscht** (34j, S192; zuletzt im Commit `6e9f4756`) | `InstrumentModels/src/zunge/` |
| `gemeinsam/` Balken | übernommen; bleibt, weil die Messung der übrigen Vorlagen ihn einbindet | `InstrumentModels/…/gemeinsam/` |
| `gemeinsam/` Eigenzerlegung, Fft, Kurve, Modal | übernommen | `projects/libs/InstrumentCore/` |
| `gemeinsam/` Rohr, Rohrschleife | übernommen (34m; die Schleife der Rechenfassung 1 durch `Wellenschleife` ersetzt); bleibt als Vorlage der Klasse 9 | `InstrumentModels/…/gemeinsam/` |
| `gemeinsam/` Koerper | nicht übernommen — LumiViz rechnet Körper mit `projects/libs/InstrumentBody` | — |
| `gemeinsam/` Json, Werkzeug | Hilfen von IC (Lautheit dort für die Hörlisten; in LumiViz `AudioCore/Lautheit`) | — |
| `gemeinsam/` Reibung | übernommen (34g) und archiviert (S323; nur die Klasse 3 band sie noch ein) | `InstrumentModels/…/common/` |
| `gemeinsam/` Membran | **übernommen und archiviert** (S299; nur die Klasse 5 band sie ein) |
| `messung/`, `setzen/` | übernommen (34e); bleiben, weil `messe`, `glaette_ziel` und die Stimmer sie einbinden — außer `Kurvenabstand.hpp` und `NelderMead.hpp`, die nichts mehr einband: **archiviert** (S299) | `projects/libs/InstrumentMeasure/` |
| `werkzeuge/stimme_stab.cpp` | **übernommen und archiviert** (S299, wie die Klasse 4) | `InstrumentMeasure/StabStimmen` |
| `werkzeuge/stimme_zunge.cpp` | **übernommen und gelöscht** (34j, S192) | `InstrumentMeasure/ZungeStimmen` |
| `werkzeuge/stimme_blech.cpp` | **übernommen und archiviert** (34m, S298; wie `07_lippe_rohr`) | `InstrumentMeasure/BlechStimmen` |
| `werkzeuge/stimme_bogen.cpp` | archiviert (S323, wie die Klasse 3) | `InstrumentMeasure/BowTuning` (neu gebaut) |
| `werkzeuge/stimme_rohrblatt.cpp` | archiviert (S326, wie die Klasse 8) | `InstrumentMeasure/ReedPipeTuning` (neu gebaut) |
| `werkzeuge/stimme_luftstrahl.cpp` | offen, mit ihrer Klasse | — |
| `werkzeuge/hoerproben.cpp`, `Sammlung.cpp`, `Hoerproben.hpp` | nicht übernommen — schrieben die IC-Hörlisten (jetzt `hoertest/listen/ic/`, Klänge unter `…\cmake\samples\Hoerproben\IC\`) | — |
| `werkzeuge/messe.cpp`, `glaette_ziel.cpp`, Tests | Vorlage | — |
| `werte/` | Abdrücke und Bezüge von IC; die übernommenen Klassen tragen ihre Teile in `tests/unit/UnitTests/werte/*_ic.txt` | — |
