# -*- coding: utf-8 -*-
"""Does a field have the same effect when EDITED as after saving+loading? (S55)

Patrik's suspicion: "the real effect only becomes visible once the preset has been
saved and is loaded again" — noticed with Movement.

The mechanism behind it is proven, not assumed:

  Loading    `loadChainFile` sets `m_pendingRuntimeReset` -> `resetRuntimes()`;
             EVERY node builds its runtime (grid, LUT, script carrier,
             textures) afresh.
  Editing    The panel mutates the parameters and calls `recompileChain()`, and
             that is simply `compileChain(m_root)` — NO runtime reset. What
             a node only reads on setup stays in its old state
             as long as its snapshot does not change.

So the same field is measured in two ways, with identical run length:

  GELADEN   `<field>.lvfx`                      — the value is in there from the start
  EDITIERT  `_default.lvfx --edit-after <field>`  — the value is set after half
                                                  the run length

If the two differ, that ALONE is not a finding yet: an effect with
history — flying stars, trails, buffers, continuous rotation — must deviate,
because the first half of the run was still computed with the default. The
first attempt (S55) therefore counted 50 "deviations", almost all of which were
none.

But the question can be measured instead of estimated, with a THIRD image:

  VORGABE   the same run without an edit

This turns the assumption into a verdict:

  TEILWEISE    edited lies between default and loaded: the edit has an effect,
               but the image still carries the previous history. For effects with
               history this is the normal case and fine.
  GLEICH       edited == loaded.

If "edited == default" remains, that is STILL NOT enough for the finding — that
was the fallacy of S55, because of which eight fields were wrongly listed as a finding.
For there are TWO causes of it:

  (a) the value does not arrive on the edit   — that is the finding
  (b) the value arrives but can no longer achieve anything, because the state
      from the first half masks it: the buffer holds its content, the
      ramp has expired, the counter is somewhere else

They are separated with a FOURTH image, the OPPOSITE DIRECTION: start = probe
(field set), edit -> base. The state of the first half is then that of the
field when SET and cannot mask the way back in the same manner.

  WIRKUNGSLOS  the opposite direction changes nothing either — the value does not arrive.
               That is the hard finding.
  VERDECKT     the opposite direction changes the image: the value DOES arrive, the
               previous history of this probe just does not let it show.
               Not a finding — a limit of the probe.

Proven (S56) on two positive controls that remove the masking and otherwise
take the same path: `bufferSave.slot` with the reader on the empty slot 7
falls from WIRKUNGSLOS to GLEICH, `mirror.slower` with `onBeatRandom` (the
ramp never comes to rest) to TEILWEISE.

Usage:
  python run_edit_probes.py [typkey ...] [--frames N] [--size WxH]
"""
from __future__ import annotations

import argparse
import sys
from datetime import datetime
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "avs"))

import compare_avsref as ca  # noqa: E402  (the path must be set before)

from run_field_probes import (ARGS_PER_FIELD, FRAMES_PER_FIELD,  # noqa: E402
                              FRAMES_PER_TYPE)

HERE = Path(__file__).parent
PROBES = HERE / "probes"

# Nodes that carry state along over the frames. For them a
# difference between "loaded" and "edited" is NOT a finding but the
# inevitable consequence of the first half of the run having been computed with
# the default. Whoever still wants to judge here needs a probe that resets the
# history — there is none.
WITH_HISTORY = {
    "multiDelay",        # delay ring
    "videoDelay",
    "bufferSave",        # buffer content
    "blitterFeedback",   # feedback
    "rotoBlitter",
    "waterBump", "water",
    "fyrewurX",          # particles
    "movingParticle",
    "bassSpin",
    "timescope",         # moving column
    "avi",               # frame index runs with the clock
    "customBpm",
    "reactionDiffusion", "fractalZoomer",  # iterative state fields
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
            # A separate comparison base means: the field only has an effect in
            # company. The edit must then start from THIS base.
            reason = tdir / f"_grund_{field}.lvfx"
            start = reason if reason.exists() else basis
            try:
                loaded = ca.load_rgb(ca.run_lumi(
                    probe, n, args.size, target_path / f"{field}_geladen",
                    args.beat_period, extra))
                edited = ca.load_rgb(ca.run_lumi(
                    start, n, args.size, target_path / f"{field}_editiert",
                    args.beat_period, extra + ["--edit-after", str(probe)]))
                mae = ca.compare(loaded, edited)["mae"]
                if mae == 0.0:
                    verdict = "GLEICH"
                else:
                    # The third image ONLY if necessary — it costs one
                    # render run and answers exactly one question: did the edit
                    # have any effect at all?
                    default_value = ca.load_rgb(ca.run_lumi(
                        start, n, args.size, target_path / f"{field}_vorgabe",
                        args.beat_period, extra))
                    if ca.compare(default_value, edited)["mae"] != 0.0:
                        verdict = "TEILWEISE"
                    else:
                        # The FOURTH image — only here, and only needed here: the
                        # opposite direction separates "does not arrive" from "is masked by
                        # the previous history" (see module header).
                        back = ca.load_rgb(ca.run_lumi(
                            probe, n, args.size, target_path / f"{field}_rueck",
                            args.beat_period, extra + ["--edit-after", str(start)]))
                        if ca.compare(loaded, back)["mae"] != 0.0:
                            verdict = "VERDECKT"
                        else:
                            verdict = "WIRKUNGSLOS"
                            ca.montage(loaded, edited,
                                       out / "montage" / f"{tdir.name}_{field}.png")
            except Exception as e:  # noqa: BLE001 — carry on per probe
                mae, verdict = 0.0, "FEHLER"
                print(f"  ERROR  {tdir.name}.{field}: {e}")
            rows.append((tdir.name, field, mae, verdict))
            if verdict not in ("GLEICH", "TEILWEISE"):
                print(f"  {verdict:12s} {tdir.name}.{field:24s} MAE {mae:.4f}")

    # Every run is ARCHIVED (see run_field_probes.py, same reason):
    # `logs/<zeitstempel>_…md` stays, `report.md` is the latest state,
    # and a partial run carries its types in the name.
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
            "der halben Lauflaenge gesetzt (`--edit-after`, bildet den "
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
