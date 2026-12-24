# -*- coding: utf-8 -*-
"""Faellt das Strang-E-Urteil: wirkt jedes Feld? (Konzept §9)

Je Knotentyp wird `_default.lvfx` EINMAL gerendert und dann gegen jede
Feld-Sonde desselben Typs gehalten. Beide Bilder teilen Untergrund, Frameszahl,
Groesse und das synthetische Audio des Standalone — es unterscheidet sie also
nichts ausser dem einen Feld.

Das Urteil nutzt aus, dass zwei Laeufe desselben Presets BIT-IDENTISCH sind
(nachgemessen S54). Deshalb ist hier, anders als beim AvsRef-Vergleich, keine
Toleranz noetig:

  WIRKT    die Bilder unterscheiden sich deutlich
  SCHWACH  sie unterscheiden sich, aber kaum (MAE < 0,001) — ansehen: entweder
           ein zu zaghafter Gegenwert oder ein Feld mit Rand-Wirkung
  STUMM    Pixel fuer Pixel gleich. Das Feld kann so nicht wirken. Ob das am
           Feld liegt oder am Gegenwert, entscheidet die Montage — deshalb wird
           sie fuer JEDE stumme Sonde geschrieben.

Aufruf:
  python run_field_probes.py [typkey ...] [--frames N] [--size WxH] [--jobs N]

--------------------------------------------- Warum es zwei tote Schalter gibt
Beide Beschleunigungs-Ideen wurden gemessen und beide bringen nichts. Sie
bleiben als Schalter erhalten, damit niemand denselben Weg noch einmal geht,
ohne die Zahlen zu kennen.

`--verzeichnis` (alle Sonden eines Typs in EINEM Prozess): 31,1 s gegen 31,3 s
bei 97 Sonden — kein Unterschied. Die Rechnung dahinter war falsch: ein
EINZELNER, kalter Aufruf braucht 960 ms und wirkt wie hohe Fixkosten, im
laufenden Sweep sind die Qt- und GL-DLLs aber im Cache und ein Start kostet
real nur ~0,3 s. Nebenbei wichen 3 von 97 Zeilen in den Nachkommastellen ab
(kein anderes Urteil) — im selben Prozess nacheinander gerendert ist eben nicht
dasselbe wie frisch gestartet.

------------------------------------------------------ Warum `--jobs` 1 bleibt
Die Zeitbasis des Standalone ist frame-gebunden (`m_time += 1/60` je Frame,
main.cpp:189), parallele Laeufe waeren also grundsaetzlich zulaessig. Gemessen
(S54, 97 Sonden, AMD Radeon 610M) bringt es aber nichts:

| seriell | 4 gleichzeitig |
|---|---|
| 31 s | 61 s |

Die GPU ist der Engpass, nicht die Reihenfolge — mehrere GL-Kontexte bremsen
sich gegenseitig aus. Schlimmer: EINE der 97 Zeilen wich in der vierten
Nachkommastelle ab (0,0305 gegen 0,0304). Das Urteil blieb zwar gleich, aber
die Bit-Identitaet zweier Laeufe ist genau die Grundlage von „STUMM = MAE exakt
null". Wer `--jobs` erhoeht, muss beides neu messen: die Zeit UND ob derselbe
Report herauskommt.
"""
from __future__ import annotations

import argparse
import os
import sys
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "avs"))

import compare_avsref as ca  # noqa: E402  (Pfad muss vorher stehen)

HERE = Path(__file__).parent
PROBES = HERE / "probes"

# Lauflaenge je Typ, wo die Vorgabe nicht passt. Drei Sekunden sind gut fuer
# beat-gebundene Effekte und schlecht fuer AKKUMULIERENDE: Colorfade addiert je
# Frame auf die Kanaele, nach 181 Frames stehen sie am Anschlag und kein
# Fader-Wert macht mehr einen Unterschied (S54).
#
# Die Zahl muss weiter auf einem Beat enden — `(frames-1) % beat_period == 0`.
# Bei Periode 30 sind das 31, 61, 91, 121 …
FRAMES_PER_TYPE: dict[str, int] = {
    "colorfade": 61,        # eine Sekunde, zwei Beats
    "fadeout": 61,          # dito: blendet sonst vollstaendig zur Zielfarbe
    "brightness": 61,
    "fastBrightness": 61,
}

# Lauflaenge je EINZELNER Sonde. Der Schlussframe ist sonst immer ein Beat —
# gut fuer beat-gebundene Felder, toedlich fuer ihre Gegenstuecke:
#
# Colorfade ersetzt im Beat-Fenster die normalen Fader durch die Beat-Fader.
# Im Beat-Frame sind `faderR/G/B` deshalb GRUNDSAETZLICH unsichtbar, egal was
# man einstellt — sie brauchen einen Schlussframe ohne Beat (60 Frames: der
# letzte Beat liegt auf Index 30, der Schlussframe ist 59). Das Fenster laesst
# sich nicht schliessen: `onBeatFrames = 0` hebt der Validator auf 1
# (EffectChain.hpp:2255). `onBeatFrames` selbst braucht umgekehrt einen
# Schlussframe INNERHALB des Fensters der Sonde (3) und ausserhalb dessen des
# Vergleichs (1) — Index 32, also zwei Frames nach dem Beat auf 30.
#
# Das Vergleichsbild wird mit derselben Zahl gerendert; die Bilder liegen je
# Lauflaenge in einem eigenen Unterordner, sonst uberschreiben sie einander.
#
# `avi.persist` ist dieselbe Bauart wie `colorfade.onBeatFrames`, nur mit
# anderen Zahlen: gemessen wird zehn Frames nach dem Beat auf Index 30 — das
# Fenster der Vorgabe (6) ist dann zu, das der Sonde (32) noch offen.
FRAMES_PER_FIELD: dict[str, int] = {
    "colorfade.faderR": 60,
    "colorfade.faderG": 60,
    "colorfade.faderB": 60,
    # Colorfade-Beat-Fenster (LumiViz-Erweiterung): der Schlussframe muss NACH
    # dem Beat liegen, sonst setzen beide Presets die Beat-Fader ohnehin — und
    # zwar WEIT dahinter, denn das Nachziehen laeuft nur EINEN Schritt je Frame.
    # 55 endet 24 Frames nach dem Beat bei 30: die Vorgabe 1 hat den Fader dann
    # 24 Schritte zurueckgezogen, der Gegenwert 30 haelt ihn noch. Mit 33 Frames
    # (drei Schritte) lag die Sonde bei 0,0002 und damit unter SCHWACH.
    "colorfade.onBeatFrames": 55,
    "avi.persist": 41,
    # Der Schlussframe ist per Konstruktion ein BEAT — fuer ein Feld, das nur
    # AUSSERHALB des Beats etwas tut, ist er blind. 196 Frames enden 15 Frames
    # nach dem letzten Beat (S56).
    # Seit die Sonde die Liste AUSSCHALTET (nur so greift das Fenster,
    # s. make_field_probes) zeigt der Schalter sich IM Beat: dann rendert
    # die Sonde und der Grund nicht. 181 endet auf einem Beat.
    # `onBeatFrames` dagegen braucht einen Schlussframe KURZ DANACH: die
    # Vorgabe 1 ist dort abgelaufen, ein groesserer Wert noch nicht.
    "list.onBeatFrames": 186,
    "multiFilter.onBeat": 196,
    "mirror.onBeatRandom": 196,
    "mosaic.durationFrames": 196,
    "interleave.beatDuration": 196,
    # Bump setzt die Tiefe auf einem Beat auf `depth2` — UNABHAENGIG von der
    # Rampenlaenge. Am Schlussframe, der selbst ein Beat ist, steht deshalb in
    # beiden Presets dieselbe Tiefe, und die Laenge ist blind (Urteil „stumm" in
    # S56 und im S57-Vollauf; die kumulierte Teillauf-Bilanz hatte den Fall
    # verloren). 201 endet 20 Frames NACH dem letzten Beat: die Vorgabe 15 ist
    # dort abgelaufen und bei `depth` angekommen, der Gegenwert 100 haelt noch —
    # bei ihm ist der Rampenschritt `|30-100|/100` als INTEGER-Division sogar 0,
    # die Tiefe faellt also gar nicht (der S46-Sonderfall).
    "bump.durationFrames": 201,
    # Custom BPM mit `skip` laesst jeden (skipCount+1)-ten Beat durch und setzt
    # den Zaehler dabei zurueck. Bei der Vorgabe 1 sind das die Beats 2, 4, 6 —
    # der SIEBTE (Frame 180) faellt heraus, und der Gegenwert 16 laesst nie
    # durch: beide loeschen am Schlussframe nicht, das Urteil war „stumm".
    # 151 Frames enden auf dem SECHSTEN Beat, den die Vorgabe durchlaesst.
    "customBpm.skipCount": 151,
    "customBpm.initCode": 151,
    "customBpm.frameCode": 151,
    "customBpm.beatCode": 151,
    # Interferences wandert auf einen Beat mit `speed` (0,2 je Frame) zu den
    # `*2`-Werten und danach zurueck. Auf dem Beat-Frame selbst hat der
    # Uebergang gerade erst angefangen, und 15 Frames spaeter ist er zurueck —
    # beides zeigt den Zielwert kaum. 186 endet FUENF Frames nach einem Beat,
    # also bei rund zwei Dritteln des Wegs (S56).
    "interferences.alpha2": 186,
    "interferences.distance2": 186,
    "interferences.speed": 186,
}

# Sonden, die ein anderes TESTSIGNAL brauchen. Das Standard-Signal des
# Standalone fuellt beide Spektrumkanaele gleich — Absicht, denn an ihm haengen
# Matrix, Modul-Sonden und alle Feld-Sonden. Kanalfelder koennen daran aber
# grundsaetzlich nichts zeigen: links, rechts und Mitte sind zwangslaeufig
# identisch. `--stereo-spektrum` macht die Kanaele unterscheidbar, und zwar
# weiterhin deterministisch (nur eine andere Formel, kein echtes Material).
# Sonde UND Vergleichsbild laufen mit denselben Schaltern, die Bilder liegen
# in einem eigenen Ordner (s. bildordner()).
ARGS_PER_FIELD: dict[str, list[str]] = {
    "timescope.channel": ["--stereo-spektrum"],
    "timescope.useChannel": ["--stereo-spektrum"],
    # Dieselbe Grenze bei jedem anderen Kanalfeld: das Standardsignal fuellt
    # beide Kanaele gleich, links/rechts/Mitte sind dann zwangslaeufig
    # identisch (S56).
    "superScope3d.audioChannel": ["--stereo-spektrum"],
    "superScope3d.spectrumSource": ["--stereo-spektrum"],
    "oscRing.channel": ["--stereo-spektrum"],
    "oscStar.channel": ["--stereo-spektrum"],
    "simpleScope.channel": ["--stereo-spektrum"],
}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("typkeys", nargs="*", help="only these types (default: all)")
    # 181 Frames = rund drei Sekunden bei 60 fps, mit `--beat-period 30` also
    # SECHS Beats — und der letzte gerenderte Frame ist selbst einer
    # ((181-1) % 30 == 0). Beides zusammen ist noetig (Vorgabe Patrik, S54):
    # ein beat-gebundener Effekt braucht Beats IM Lauf, und seine Wirkung muss
    # im Schlussbild stehen. Mit 40 Frames war `onBeatClear` sechsmal stumm —
    # der Knoten loeschte brav, nur wurde der Untergrund im Folgeframe wieder
    # darueber gezeichnet. Mit 181 wirken alle sechs Felder.
    ap.add_argument("--frames", type=int, default=181)
    ap.add_argument("--size", default="320x240")
    ap.add_argument("--beat-period", type=int, default=30)
    ap.add_argument("--out", type=Path, default=HERE / "../../../out/field_probes")
    ap.add_argument("--verzeichnis", action="store_true",
                    help="all probes of a type in ONE process. Measured: no "
                         "time gained (see the head of the file) — only for cross-checks")
    ap.add_argument("--jobs", type=int, default=1,
                    help="simultaneous render processes. Default 1 — MEASURE before "
                         "raising it (see the head of the file)")
    args = ap.parse_args()

    if args.beat_period > 0 and (args.frames - 1) % args.beat_period != 0:
        next_ = ((args.frames - 1) // args.beat_period + 1) * args.beat_period + 1
        print(f"WARNING: the last frame ({args.frames - 1}) is not a beat — "
              f"beat-bound fields then appear to do nothing. "
              f"Suitable would be {next_} Frames.")

    types = sorted(d for d in PROBES.iterdir() if d.is_dir()) if PROBES.exists() else []
    if args.typkeys:
        types = [d for d in types if d.name in args.typkeys]
    if not types:
        print("ERROR: no probes — run make_field_probes.py first")
        return 2

    out: Path = args.out.resolve()
    (out / "bilder").mkdir(parents=True, exist_ok=True)
    (out / "montage").mkdir(exist_ok=True)

    # ---------------------------------------------------------------- rendern
    # Alle Bilder ZUERST und PARALLEL. Das ist gefahrlos, weil die Zeitbasis des
    # Standalone frame-gebunden ist (`m_time += 1/60` je Frame, main.cpp:189) —
    # ein Lauf rechnet dieselben Bilder, egal wie schnell er drankommt. Nur
    # `customBpm.arbitrary` liest die echte Uhr; seine Sonde ist entsprechend
    # gekennzeichnet. Das Urteil selbst bleibt sequenziell, es ist billig.
    def frames_for(type_: str, field: str | None = None) -> int:
        if field is not None and f"{type_}.{field}" in FRAMES_PER_FIELD:
            return FRAMES_PER_FIELD[f"{type_}.{field}"]
        return FRAMES_PER_TYPE.get(type_, args.frames)

    def args_for(type_: str, field: str | None = None) -> list[str]:
        return ARGS_PER_FIELD.get(f"{type_}.{field}", []) if field is not None else []

    def comparison_file(tdir: Path, field: str) -> Path:
        """Womit die Sonde gehalten wird: eigener Grund, sonst `_default`."""
        own = tdir / f"_grund_{field}.lvfx"
        return own if own.exists() else tdir / "_default.lvfx"

    def image_folder(type_: str, n: int, args_: list[str]) -> str:
        """Ein Ordner je (Lauflaenge, Testsignal) — sonst ueberschreiben sich
        zwei Laeufe DERSELBEN Datei unter verschiedenen Bedingungen."""
        marker = "".join(a.lstrip("-")[:6] for a in args_)
        return f"f{n}{'_' + marker if marker else ''}"

    # Ein Auftrag ist (Preset, Lauflaenge) — dieselbe Datei kann unter ZWEI
    # Laengen gebraucht werden (`_default` als Vergleich fuer eine Sonde mit
    # eigener Lauflaenge). Deshalb landet jedes Bild in `bilder/<typ>/f<N>/`.
    tasks: list[tuple[Path, int, tuple]] = []
    seen: set[tuple[Path, int, tuple]] = set()
    for tdir in types:
        images = out / "bilder" / tdir.name
        images.mkdir(parents=True, exist_ok=True)
        for old in images.rglob("*.png"):
            old.unlink()          # nie auf Bildern einer frueheren Fassung urteilen
        for probe in sorted(tdir.glob("*.lvfx")):
            if probe.name.startswith("_"):
                continue          # _default und die _grund_-Vergleichsbilder
            n = frames_for(tdir.name, probe.stem)
            a = tuple(args_for(tdir.name, probe.stem))
            for file in (probe, comparison_file(tdir, probe.stem)):
                if (file, n, a) not in seen:
                    seen.add((file, n, a))
                    tasks.append((file, n, a))

    done: dict[tuple[Path, int, tuple], Path] = {}
    error_text: dict[tuple[Path, int, tuple], str] = {}

    def render(job: tuple[Path, int, tuple]) -> None:
        lvfx, n, a = job
        try:
            done[job] = ca.run_lumi(
                lvfx, n, args.size,
                out / "bilder" / lvfx.parent.name / image_folder(lvfx.parent.name, n, list(a)),
                args.beat_period, list(a))
        except Exception as e:  # noqa: BLE001 — je Sonde weitermachen
            error_text[job] = str(e)

    def render_folder(tdir: Path) -> None:
        """Alle Sonden EINES Typs in EINEM Prozess (`--auto` nimmt Verzeichnisse).

        Der Prozessstart kostet ~800 ms, das Rendern von 40 Frames nur ~160 ms
        (gemessen S54) — je Sonde ein eigener Prozess verschenkt also den
        Grossteil der Laufzeit an Qt- und GL-Initialisierung.
        """
        n = frames_for(tdir.name)
        target_path = out / "bilder" / tdir.name / image_folder(tdir.name, n, [])
        try:
            ca.run_lumi_dir(tdir, n, args.size, target_path, args.beat_period)
        except Exception as e:  # noqa: BLE001 — je Typ weitermachen
            for f in tdir.glob("*.lvfx"):
                error_text[(f, n, ())] = str(e)
            return
        for f in tdir.glob("*.lvfx"):
            png = target_path / f"{f.name.replace('.', '_')}_auto.png"
            if png.exists():
                done[(f, n, ())] = png
            else:
                error_text[(f, n, ())] = f"no image: {png.name}"

    if args.verzeichnis:
        # Ein Verzeichnis = EINE Lauflaenge. Felder mit eigener Laenge wuerden
        # still unter der falschen gemessen — lieber abbrechen als falsch
        # urteilen.
        affected = sorted(k for k in FRAMES_PER_FIELD
                           if k.split(".", 1)[0] in {t.name for t in types})
        if affected:
            print("ERROR: --verzeichnis does not support run lengths per field "
                  "(FRAMES_PER_FIELD): " + ", ".join(affected))
            return 2
        print(f"Rendering: {len(tasks)} probes in {len(types)} processes "
              f"(one directory per type) …")
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            list(pool.map(render_folder, types))
    else:
        print(f"Rendering: {len(tasks)} images one by one, {args.jobs} at the same time …")
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            list(pool.map(render, tasks))
    if error_text:
        print(f"  {len(error_text)} images could not be rendered")

    def image(p: Path, n: int, a: tuple = ()):
        if (p, n, a) in error_text or (p, n, a) not in done:
            raise RuntimeError(error_text.get((p, n, a), f"no image: {p.name}"))
        return ca.load_rgb(done[(p, n, a)])

    # ----------------------------------------------------------------- urteilen
    rows: list[tuple[str, str, int, float, str]] = []
    for tdir in types:
        if not (tdir / "_default.lvfx").exists():
            print(f"  ERROR  {tdir.name}: _default.lvfx is missing")
            continue

        for probe in sorted(tdir.glob("*.lvfx")):
            if probe.name.startswith("_"):
                continue           # _default und die _grund_-Vergleichsbilder
            field = probe.stem
            n = frames_for(tdir.name, field)
            a = tuple(args_for(tdir.name, field))
            try:
                measured = image(probe, n, a)
                # Felder, die nur in Gesellschaft wirken, haben einen eigenen
                # Vergleichsgrund (make_field_probes: GRUNDKONFIG) — sonst
                # zaehlte der Nachbar als zweiter Unterschied mit.
                comparison = image(comparison_file(tdir, field), n, a)
                mae = ca.compare(comparison, measured)["mae"]
                verdict = ("STUMM" if mae == 0.0 else
                          "SCHWACH" if mae < 0.001 else "WIRKT")
                if verdict != "WIRKT":
                    ca.montage(comparison, measured,
                               out / "montage" / f"{tdir.name}_{field}.png")
            except Exception as e:  # noqa: BLE001
                mae, verdict = 0.0, "FEHLER"
                print(f"  ERROR  {tdir.name}.{field}: {e}")
            rows.append((tdir.name, field, n, mae, verdict))
            extra_part = "" if n == frames_for(tdir.name) else f"  [{n} Frames]"
            print(f"  {verdict:7s} {tdir.name}.{field:24s} MAE {mae:.4f}{extra_part}")

    # Jeder Lauf wird ARCHIVIERT — `logs/<zeitstempel>_…md` bleibt stehen,
    # `report.md` ist immer der letzte Stand. Zwei Gruende (beide in S55
    # passiert, Vorgabe Patrik):
    #   * Ein TEILLAUF ueberschrieb den Vollauf-Report; danach stand nur noch
    #     `avi` drin und die Gesamtzahlen waren weg.
    #   * Die Konsolenausgabe war durch `tail` gefiltert, also liessen sich die
    #     Einzelurteile auch dort nicht mehr nachlesen — alles neu messen.
    # Zusaetzlich traegt der Teillauf seine Typen im Namen.
    count = {u: sum(1 for r in rows if r[4] == u) for u in
            ("WIRKT", "SCHWACH", "STUMM", "FEHLER")}
    part = "_".join(sorted(args.typkeys))[:60]
    name = f"report{'_' + part if part else ''}.md"
    stamp = datetime.now().strftime("%Y-%m-%d_%H%M%S")

    header = (f"# Feld-Sonden (Strang E) — {args.frames} Frames, {args.size}\n\n"
            f"**Lauf:** {datetime.now():%Y-%m-%d %H:%M:%S} · "
            f"`--beat-period {args.beat_period}` · "
            f"{'alle Typen' if not part else 'nur ' + ', '.join(sorted(args.typkeys))}\n\n"
            "**Ergebnis:** "
            + " · ".join(f"{k} {v}" for k, v in count.items() if v) + "\n\n"
            "Urteil gegen `_default` desselben Typs; beide Laeufe teilen "
            "Untergrund und Audio. Die Spalte `Frames` weicht ab, wo Typ "
            "oder Feld eine eigene Lauflaenge brauchen "
            "(FRAMES_JE_TYP / FRAMES_JE_FELD).\n\n"
            "| Typ | Feld | Frames | MAE | Urteil |\n|---|---|---|---|---|\n")
    text = header + "".join(f"| {type_} | {field} | {n} | {mae:.4f} | {verdict} |\n"
                          for type_, field, n, mae, verdict in rows)

    (out / "logs").mkdir(exist_ok=True)
    for target_path in (out / name, out / "logs" / f"{stamp}_{name}"):
        target_path.write_text(text, encoding="utf-8", newline="")

    print(f"\nReport: {out / name}")
    print(f"Log:    {out / 'logs' / f'{stamp}_{name}'}")
    print("  " + " · ".join(f"{k} {v}" for k, v in count.items() if v))
    return 0 if count["STUMM"] == 0 and count["FEHLER"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
