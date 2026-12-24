# -*- coding: utf-8 -*-
"""Delivers the strand E verdict: does every field have an effect? (concept §9)

Per node type `_default.lvfx` is rendered ONCE and then held against every
field probe of the same type. Both images share background, frame count,
size and the synthetic audio of the standalone — so nothing distinguishes them
except the one field.

The verdict makes use of the fact that two runs of the same preset are BIT-IDENTICAL
(verified in S54). Unlike the AvsRef comparison, no tolerance is therefore
needed here:

  WIRKT    the images differ clearly
  SCHWACH  they differ, but barely (MAE < 0.001) — take a look: either
           a too timid counter value or a field with a marginal effect
  STUMM    pixel for pixel the same. The field cannot have an effect this way. Whether
           that is due to the field or to the counter value is decided by the montage —
           which is why it is written for EVERY mute probe.

Usage:
  python run_field_probes.py [typkey ...] [--frames N] [--size WxH] [--jobs N]

--------------------------------------------- why there are two dead switches
Both acceleration ideas were measured and neither gains anything. They
are kept as switches so that nobody goes down the same path again
without knowing the numbers.

`--verzeichnis` (all probes of one type in ONE process): 31.1 s versus 31.3 s
for 97 probes — no difference. The calculation behind it was wrong: a
SINGLE, cold call takes 960 ms and looks like high fixed costs, but in a
running sweep the Qt and GL DLLs are cached and a start really costs
only ~0.3 s. Incidentally, 3 of 97 lines deviated in the decimal places
(no different verdict) — rendered one after the other in the same process is just not
the same as freshly started.

------------------------------------------------------ why `--jobs` stays at 1
The time base of the standalone is tied to frames (`m_time += 1/60` per frame,
main.cpp:189), so parallel runs would be permissible in principle. But measured
(S54, 97 probes, AMD Radeon 610M) it gains nothing:

| serial | 4 at the same time |
|---|---|
| 31 s | 61 s |

The GPU is the bottleneck, not the order — several GL contexts slow
each other down. Worse: ONE of the 97 lines deviated in the fourth
decimal place (0.0305 versus 0.0304). The verdict did stay the same, but
the bit identity of two runs is exactly the basis of "STUMM = MAE exactly
zero". Whoever raises `--jobs` must re-measure both: the time AND whether the same
report comes out.
"""
from __future__ import annotations

import argparse
import os
import sys
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "avs"))

import compare_avsref as ca  # noqa: E402  (the path must be set before)

HERE = Path(__file__).parent
PROBES = HERE / "probes"

# Run length per type where the default does not fit. Three seconds are good for
# beat-bound effects and bad for ACCUMULATING ones: Colorfade adds to the
# channels every frame, after 181 frames they are at the limit and no
# fader value makes a difference any more (S54).
#
# The number must still end on a beat — `(frames-1) % beat_period == 0`.
# With period 30 these are 31, 61, 91, 121 …
FRAMES_PER_TYPE: dict[str, int] = {
    "colorfade": 61,        # one second, two beats
    "fadeout": 61,          # likewise: otherwise fades completely to the target color
    "brightness": 61,
    "fastBrightness": 61,
}

# Run length per SINGLE probe. The final frame is otherwise always a beat —
# good for beat-bound fields, deadly for their counterparts:
#
# In the beat window Colorfade replaces the normal faders with the beat faders.
# In the beat frame `faderR/G/B` are therefore FUNDAMENTALLY invisible, whatever
# is set — they need a final frame without a beat (60 frames: the
# last beat is at index 30, the final frame is 59). The window cannot
# be closed: the validator raises `onBeatFrames = 0` to 1
# (EffectChain.hpp:2255). `onBeatFrames` itself conversely needs a
# final frame INSIDE the window of the probe (3) and outside that of the
# comparison (1) — index 32, i.e. two frames after the beat at 30.
#
# The comparison image is rendered with the same number; the images are stored in
# a separate subfolder per run length, otherwise they overwrite each other.
#
# `avi.persist` is the same design as `colorfade.onBeatFrames`, only with
# different numbers: measuring takes place ten frames after the beat at index 30 — the
# window of the default (6) is then closed, that of the probe (32) still open.
FRAMES_PER_FIELD: dict[str, int] = {
    "colorfade.faderR": 60,
    "colorfade.faderG": 60,
    "colorfade.faderB": 60,
    # Colorfade beat window (LumiViz extension): the final frame must be AFTER
    # the beat, otherwise both presets set the beat faders anyway — and
    # FAR behind it, because the pulling runs only ONE step per frame.
    # 55 ends 24 frames after the beat at 30: the default 1 has then pulled the fader
    # back by 24 steps, the counter value 30 still holds it. With 33 frames
    # (three steps) the probe was at 0.0002 and thus below SCHWACH.
    "colorfade.onBeatFrames": 55,
    "avi.persist": 41,
    # By construction the final frame is a BEAT — for a field that only does something
    # OUTSIDE the beat it is blind. 196 frames end 15 frames
    # after the last beat (S56).
    # Since the probe switches the list OFF (only then does the window apply,
    # see make_field_probes), the switch shows ON the beat: then the
    # probe renders and the base does not. 181 ends on a beat.
    # `onBeatFrames`, on the other hand, needs a final frame SHORTLY AFTER: the
    # default 1 has expired there, a larger value has not yet.
    "list.onBeatFrames": 186,
    "multiFilter.onBeat": 196,
    "mirror.onBeatRandom": 196,
    "mosaic.durationFrames": 196,
    "interleave.beatDuration": 196,
    # On a beat Bump sets the depth to `depth2` — REGARDLESS of the
    # ramp length. At the final frame, which is itself a beat, both presets
    # therefore have the same depth, and the length is blind (verdict "mute" in
    # S56 and in the S57 full run; the cumulative tally of the partial runs had lost
    # the case). 201 ends 20 frames AFTER the last beat: the default 15 has
    # expired there and arrived at `depth`, the counter value 100 still holds —
    # with it the ramp step `|30-100|/100` as an INTEGER division is even 0,
    # so the depth does not fall at all (the S46 special case).
    "bump.durationFrames": 201,
    # Custom BPM with `skip` lets every (skipCount+1)-th beat through and resets
    # the counter in doing so. With the default 1 these are the beats 2, 4, 6 —
    # the SEVENTH (frame 180) drops out, and the counter value 16 never lets
    # one through: neither clears at the final frame, the verdict was "mute".
    # 151 frames end on the SIXTH beat, which the default lets through.
    "customBpm.skipCount": 151,
    "customBpm.initCode": 151,
    "customBpm.frameCode": 151,
    "customBpm.beatCode": 151,
    # On a beat Interferences moves with `speed` (0.2 per frame) to the
    # `*2` values and then back. On the beat frame itself the
    # transition has only just begun, and 15 frames later it is back —
    # both barely show the target value. 186 ends FIVE frames after a beat,
    # i.e. at about two thirds of the way (S56).
    "interferences.alpha2": 186,
    "interferences.distance2": 186,
    "interferences.speed": 186,
}

# Probes that need a different TEST SIGNAL. The standard signal of the
# standalone fills both spectrum channels equally — intentionally, because the
# matrix, the module probes and all field probes depend on it. But channel fields
# fundamentally cannot show anything with it: left, right and center are inevitably
# identical. `--stereo-spektrum` makes the channels distinguishable, and still
# deterministically (just a different formula, no real material).
# Probe AND comparison image run with the same switches, the images are stored
# in a separate folder (see image_folder()).
ARGS_PER_FIELD: dict[str, list[str]] = {
    "timescope.channel": ["--stereo-spektrum"],
    "timescope.useChannel": ["--stereo-spektrum"],
    # The same limit with every other channel field: the standard signal fills
    # both channels equally, left/right/center are then inevitably
    # identical (S56).
    "superScope3d.audioChannel": ["--stereo-spektrum"],
    "superScope3d.spectrumSource": ["--stereo-spektrum"],
    "oscRing.channel": ["--stereo-spektrum"],
    "oscStar.channel": ["--stereo-spektrum"],
    "simpleScope.channel": ["--stereo-spektrum"],
}


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("typkeys", nargs="*", help="only these types (default: all)")
    # 181 frames = about three seconds at 60 fps, so with `--beat-period 30`
    # SIX beats — and the last rendered frame is itself one
    # ((181-1) % 30 == 0). Both together are necessary (instruction from Patrik, S54):
    # a beat-bound effect needs beats DURING the run, and its effect must
    # be in the final image. With 40 frames `onBeatClear` was mute six times —
    # the node dutifully cleared, but the background was drawn over it again
    # in the next frame. With 181 all six fields have an effect.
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

    # ---------------------------------------------------------------- render
    # All images FIRST and IN PARALLEL. This is safe because the time base of the
    # standalone is tied to frames (`m_time += 1/60` per frame, main.cpp:189) —
    # a run computes the same images no matter how quickly it gets its turn. Only
    # `customBpm.arbitrary` reads the real clock; its probe is marked
    # accordingly. The verdict itself stays sequential, it is cheap.
    def frames_for(type_: str, field: str | None = None) -> int:
        if field is not None and f"{type_}.{field}" in FRAMES_PER_FIELD:
            return FRAMES_PER_FIELD[f"{type_}.{field}"]
        return FRAMES_PER_TYPE.get(type_, args.frames)

    def args_for(type_: str, field: str | None = None) -> list[str]:
        return ARGS_PER_FIELD.get(f"{type_}.{field}", []) if field is not None else []

    def comparison_file(tdir: Path, field: str) -> Path:
        """What the probe is held against: its own base, otherwise `_default`."""
        own = tdir / f"_grund_{field}.lvfx"
        return own if own.exists() else tdir / "_default.lvfx"

    def image_folder(type_: str, n: int, args_: list[str]) -> str:
        """One folder per (run length, test signal) — otherwise two runs of
        THE SAME file under different conditions overwrite each other."""
        marker = "".join(a.lstrip("-")[:6] for a in args_)
        return f"f{n}{'_' + marker if marker else ''}"

    # A job is (preset, run length) — the same file can be needed at TWO
    # lengths (`_default` as the comparison for a probe with its
    # own run length). That is why every image ends up in `bilder/<type_>/f<N>/`.
    tasks: list[tuple[Path, int, tuple]] = []
    seen: set[tuple[Path, int, tuple]] = set()
    for tdir in types:
        images = out / "bilder" / tdir.name
        images.mkdir(parents=True, exist_ok=True)
        for old in images.rglob("*.png"):
            old.unlink()          # never judge by images of an earlier version
        for probe in sorted(tdir.glob("*.lvfx")):
            if probe.name.startswith("_"):
                continue          # _default and the _grund_ comparison images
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
        except Exception as e:  # noqa: BLE001 — carry on per probe
            error_text[job] = str(e)

    def render_folder(tdir: Path) -> None:
        """All probes of ONE type in ONE process (`--auto` accepts directories).

        Starting the process costs ~800 ms, rendering 40 frames only ~160 ms
        (measured in S54) — so a separate process per probe wastes the
        bulk of the runtime on Qt and GL initialization.
        """
        n = frames_for(tdir.name)
        target_path = out / "bilder" / tdir.name / image_folder(tdir.name, n, [])
        try:
            ca.run_lumi_dir(tdir, n, args.size, target_path, args.beat_period)
        except Exception as e:  # noqa: BLE001 — carry on per type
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
        # One directory = ONE run length. Fields with their own length would
        # silently be measured at the wrong one — better to abort than to judge
        # wrongly.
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

    # ----------------------------------------------------------------- judge
    rows: list[tuple[str, str, int, float, str]] = []
    for tdir in types:
        if not (tdir / "_default.lvfx").exists():
            print(f"  ERROR  {tdir.name}: _default.lvfx is missing")
            continue

        for probe in sorted(tdir.glob("*.lvfx")):
            if probe.name.startswith("_"):
                continue           # _default and the _grund_ comparison images
            field = probe.stem
            n = frames_for(tdir.name, field)
            a = tuple(args_for(tdir.name, field))
            try:
                measured = image(probe, n, a)
                # Fields that only have an effect in company have their own
                # comparison base (make_field_probes: BASE_CONFIG) — otherwise
                # the neighbor would count as a second difference.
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

    # Every run is ARCHIVED — `logs/<zeitstempel>_…md` stays,
    # `report.md` is always the latest state. Two reasons (both happened in S55,
    # Patrik's requirement):
    #   * A PARTIAL RUN overwrote the full-run report; afterwards it held only
    #     `avi` and the overall numbers were gone.
    #   * The console output was filtered through `tail`, so the individual
    #     verdicts could not be looked up there either — everything had to be measured again.
    # In addition, a partial run carries its types in the name.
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
