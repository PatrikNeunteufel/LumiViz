# -*- coding: utf-8 -*-
"""Wirkt ein Feld beim EDITIEREN genauso wie nach Speichern+Laden? (S55)

Verdacht Patrik: „der wirkliche Effekt wird erst sichtbar, wenn man das Preset
gespeichert hat und es wieder geladen wird" — bemerkt an Movement.

Der Mechanismus dahinter ist belegt, nicht vermutet:

  Laden      `loadChainFile` setzt `m_pendingRuntimeReset` -> `resetRuntimes()`;
             JEDER Knoten baut seine Runtime (Gitter, LUT, Skript-Traeger,
             Texturen) frisch auf.
  Editieren  Das Panel mutiert die Parameter und ruft `recompileChain()`, und
             das ist schlicht `compileChain(m_root)` — KEIN Runtime-Reset. Was
             ein Knoten nur beim Aufbau liest, bleibt auf dem alten Stand,
             solange sein Schnappschuss sich nicht aendert.

Gemessen wird deshalb dasselbe Feld auf zwei Wegen, mit identischer Lauflaenge:

  GELADEN   `<feld>.lvfx`                       — Wert steht von Anfang an drin
  EDITIERT  `_default.lvfx --edit-nach <feld>`  — Wert wird nach der halben
                                                  Lauflaenge gesetzt

Unterscheiden sich die beiden, ist das ALLEIN noch kein Befund: ein Effekt mit
Verlauf — fliegende Sterne, Trails, Puffer, laufende Rotation — muss abweichen,
weil die erste Haelfte des Laufs noch unter der Vorgabe gerechnet wurde. Der
erste Anlauf (S55) zaehlte deshalb 50 „Abweichungen", die fast alle keine
waren.

Die Frage laesst sich aber messen statt schaetzen, mit einem DRITTEN Bild:

  VORGABE   derselbe Lauf ohne Edit

Damit wird aus der Vermutung ein Urteil:

  TEILWEISE    editiert liegt zwischen Vorgabe und geladen: der Edit wirkt,
               das Bild traegt aber noch die Vorgeschichte. Bei Effekten mit
               Verlauf ist das der Normalfall und in Ordnung.
  GLEICH       editiert == geladen.

Bleibt „editiert == Vorgabe", reicht das aber NOCH NICHT fuer den Befund — das
war der Fehlschluss von S55, an dem acht Felder zu Unrecht als Befund standen.
Denn dafuer gibt es ZWEI Ursachen:

  (a) der Wert kommt beim Edit nicht an   — das ist der Befund
  (b) der Wert kommt an, kann aber nichts mehr ausrichten, weil der Zustand
      aus der ersten Haelfte ihn verdeckt: der Puffer haelt seinen Inhalt, die
      Rampe ist abgelaufen, der Zaehler steht anderswo

Getrennt wird das mit einem VIERTEN Bild, der GEGENRICHTUNG: Start = Sonde
(Feld gesetzt), Edit -> Grund. Der Zustand der ersten Haelfte ist dann der des
GESETZTEN Feldes und kann den Rueckweg nicht auf dieselbe Weise verdecken.

  WIRKUNGSLOS  auch die Gegenrichtung aendert nichts — der Wert kommt nicht an.
               Das ist der harte Befund.
  VERDECKT     die Gegenrichtung aendert das Bild: der Wert KOMMT an, die
               Vorgeschichte dieser Sonde laesst ihn nur nicht zur Geltung
               kommen. Kein Befund — eine Grenze der Sonde.

Belegt (S56) an zwei Positivkontrollen, die die Verdeckung wegnehmen und sonst
denselben Weg fahren: `bufferSave.slot` mit dem Leser auf dem leeren Slot 7
faellt von WIRKUNGSLOS auf GLEICH, `mirror.slower` mit `onBeatRandom` (die
Rampe kommt nie zur Ruhe) auf TEILWEISE.

Aufruf:
  python run_edit_probes.py [typkey ...] [--frames N] [--size WxH]
"""
from __future__ import annotations

import argparse
import sys
from datetime import datetime
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "avs"))

import compare_avsref as ca  # noqa: E402  (Pfad muss vorher stehen)

from run_field_probes import (ARGS_PER_FIELD, FRAMES_PER_FIELD,  # noqa: E402
                              FRAMES_PER_TYPE)

HERE = Path(__file__).parent
PROBES = HERE / "probes"

# Knoten, die Zustand ueber die Frames mitschleppen. Bei ihnen ist ein
# Unterschied zwischen „geladen" und „editiert" KEIN Befund, sondern die
# zwangslaeufige Folge davon, dass die erste Haelfte des Laufs mit der Vorgabe
# gerechnet wurde. Wer hier trotzdem urteilen will, braucht eine Sonde, die den
# Verlauf zuruecksetzt — die gibt es nicht.
WITH_HISTORY = {
    "multiDelay",        # Verzoegerungsring
    "videoDelay",
    "bufferSave",        # Puffer-Inhalt
    "blitterFeedback",   # Rueckkopplung
    "rotoBlitter",
    "waterBump", "water",
    "fyrewurX",          # Partikel
    "movingParticle",
    "bassSpin",
    "timescope",         # wandernde Spalte
    "avi",               # Frame-Index laeuft mit der Uhr
    "customBpm",
    "reactionDiffusion", "fractalZoomer",  # iterative Zustandsfelder
    "milkdrop",
}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("typkeys", nargs="*", help="only these types (default: all)")
    ap.add_argument("--frames", type=int, default=181)
    ap.add_argument("--size", default="320x240")
    ap.add_argument("--beat-period", type=int, default=30)
    ap.add_argument("--out", type=Path, default=HERE / "../../../out/edit_probes")
    args = ap.parse_args()

    types = sorted(d for d in PROBES.iterdir() if d.is_dir()) if PROBES.exists() else []
    if args.typkeys:
        types = [d for d in types if d.name in args.typkeys]
    if not types:
        print("ERROR: no probes — run make_field_probes.py first")
        return 2

    out: Path = args.out.resolve()
    (out / "bilder").mkdir(parents=True, exist_ok=True)
    (out / "montage").mkdir(exist_ok=True)

    def frames_for(type_: str, field: str) -> int:
        return FRAMES_PER_FIELD.get(f"{type_}.{field}",
                                  FRAMES_PER_TYPE.get(type_, args.frames))

    rows: list[tuple[str, str, float, str]] = []
    for tdir in types:
        basis = tdir / "_default.lvfx"
        if not basis.exists():
            continue
        target_path = out / "bilder" / tdir.name
        target_path.mkdir(parents=True, exist_ok=True)
        for old in target_path.glob("*.png"):
            old.unlink()

        for probe in sorted(tdir.glob("*.lvfx")):
            if probe.name.startswith("_"):
                continue
            field = probe.stem
            n = frames_for(tdir.name, field)
            extra = list(ARGS_PER_FIELD.get(f"{tdir.name}.{field}", []))
            # Ein eigener Vergleichsgrund heisst: das Feld wirkt nur in
            # Gesellschaft. Der Edit muss dann von DIESEM Grund ausgehen.
            reason = tdir / f"_grund_{field}.lvfx"
            start = reason if reason.exists() else basis
            try:
                loaded = ca.load_rgb(ca.run_lumi(
                    probe, n, args.size, target_path / f"{field}_geladen",
                    args.beat_period, extra))
                edited = ca.load_rgb(ca.run_lumi(
                    start, n, args.size, target_path / f"{field}_editiert",
                    args.beat_period, extra + ["--edit-nach", str(probe)]))
                mae = ca.compare(loaded, edited)["mae"]
                if mae == 0.0:
                    verdict = "GLEICH"
                else:
                    # Das dritte Bild NUR wenn noetig — es kostet einen
                    # Renderlauf und beantwortet genau eine Frage: hat der Edit
                    # ueberhaupt etwas bewirkt?
                    default_value = ca.load_rgb(ca.run_lumi(
                        start, n, args.size, target_path / f"{field}_vorgabe",
                        args.beat_period, extra))
                    if ca.compare(default_value, edited)["mae"] != 0.0:
                        verdict = "TEILWEISE"
                    else:
                        # Das VIERTE Bild — nur hier, und nur hier noetig: die
                        # Gegenrichtung trennt „kommt nicht an" von „wird von
                        # der Vorgeschichte verdeckt" (s. Modulkopf).
                        back = ca.load_rgb(ca.run_lumi(
                            probe, n, args.size, target_path / f"{field}_rueck",
                            args.beat_period, extra + ["--edit-nach", str(start)]))
                        if ca.compare(loaded, back)["mae"] != 0.0:
                            verdict = "VERDECKT"
                        else:
                            verdict = "WIRKUNGSLOS"
                            ca.montage(loaded, edited,
                                       out / "montage" / f"{tdir.name}_{field}.png")
            except Exception as e:  # noqa: BLE001 — je Sonde weitermachen
                mae, verdict = 0.0, "FEHLER"
                print(f"  ERROR  {tdir.name}.{field}: {e}")
            rows.append((tdir.name, field, mae, verdict))
            if verdict not in ("GLEICH", "TEILWEISE"):
                print(f"  {verdict:12s} {tdir.name}.{field:24s} MAE {mae:.4f}")

    # Jeder Lauf wird ARCHIVIERT (s. run_field_probes.py, gleicher Grund):
    # `logs/<zeitstempel>_…md` bleibt stehen, `report.md` ist der letzte Stand,
    # und ein Teillauf traegt seine Typen im Namen.
    count = {u: sum(1 for r in rows if r[3] == u) for u in
            ("GLEICH", "TEILWEISE", "VERDECKT", "WIRKUNGSLOS", "FEHLER")}
    part = "_".join(sorted(args.typkeys))[:60]
    name = f"report{'_' + part if part else ''}.md"
    stamp = datetime.now().strftime("%Y-%m-%d_%H%M%S")

    text = ("# Edit-Sonden (S55) — wirkt ein Feld beim Editieren wie nach "
            "dem Laden?\n\n"
            f"**Lauf:** {datetime.now():%Y-%m-%d %H:%M:%S} · "
            f"{args.frames} Frames, {args.size} · "
            f"`--beat-period {args.beat_period}` · "
            f"{'alle Typen' if not part else 'nur ' + ', '.join(sorted(args.typkeys))}\n\n"
            "**Ergebnis:** "
            + " · ".join(f"{k} {v}" for k, v in count.items() if v) + "\n\n"
            "`GELADEN` = Wert steht im Preset · `EDITIERT` = Wert wird nach "
            "der halben Lauflaenge gesetzt (`--edit-nach`, bildet den "
            "Panel-Weg nach: Params tauschen + `recompileChain()`, KEIN "
            "Runtime-Reset).\n\n"
            "`TEILWEISE` = der Edit wirkt, das Bild traegt aber noch die "
            "Vorgeschichte — bei Effekten mit Verlauf der Normalfall.\n\n"
            "Ist editiert Pixel fuer Pixel die Vorgabe, entscheidet die "
            "GEGENRICHTUNG (Start = Sonde, Edit -> Grund): aendert sie das "
            "Bild, kommt der Wert an und wird hier nur von der Vorgeschichte "
            "verdeckt (`VERDECKT`, kein Befund). Aendert auch sie nichts, "
            "kommt der Wert nicht an (`WIRKUNGSLOS`, Befund).\n\n"
            "| Typ | Feld | MAE | Urteil |\n|---|---|---|---|\n"
            + "".join(f"| {type_} | {field} | {mae:.4f} | {verdict} |\n"
                      for type_, field, mae, verdict in rows))

    (out / "logs").mkdir(exist_ok=True)
    for target_path in (out / name, out / "logs" / f"{stamp}_{name}"):
        target_path.write_text(text, encoding="utf-8", newline="")

    print(f"\nReport: {out / name}")
    print(f"Log:    {out / 'logs' / f'{stamp}_{name}'}")
    print("  " + " · ".join(f"{k} {v}" for k, v in count.items() if v))
    return 0 if count["WIRKUNGSLOS"] == 0 and count["FEHLER"] == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
