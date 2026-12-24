# -*- coding: utf-8 -*-
"""Diff harness MilkDrop: MilkdropRef (original core) vs. MilkdropStandalone.

Task 1 of the calibration plan (`docs/visuals/Kalibrier_Plan_Mitgelieferte_Presets.md`).
Counterpart of `compare_avsref.py` for the MilkDrop branch.

Why a tool of its own — two mistakes turned all batch numbers so far
into mere guide values:

1. **One process per preset.** `--auto <ordner>` renders all presets in ONE
   process, and MilkDrop presets inherit the image of their predecessor (original
   behaviour, not an error). In the batch `Helix` showed a heart from
   `Dancing Hearts`, which runs before it alphabetically (Patrik's finding, S73). This
   tool restarts **both** sides for each preset.
2. **Several frame markers.** MilkDrop is a feedback system: a
   tiny deviation in frame 3 can produce a completely different still image by
   frame 120, although both sides show the preset correctly. A
   single frame mixes real error and phase offset. Measurements are
   therefore taken at 10/30/120 (`--frames`); early weighs more.

`compare_ref.py` stays alongside — it evaluates screenshots of a
triage run and renders nothing itself.

Usage:
  python compare_milkref.py                          # the 19 bundled ones
  python compare_milkref.py path/preset.milk ...     # individual presets
  python compare_milkref.py --presets DIR            # whole folder
  python compare_milkref.py --frames 10,30,120 --size 640x480 --out DIR
  python compare_milkref.py --formate aspekt,monitor   # formats side by side (S81)

Notes:
- The reference needs the MilkDrop folder structure (`<root_node>/data/include.fx`
  next to `<root_node>/presets/`, tool guide 2.5). This script builds it
  itself in the output directory.
- The standalones render in the GUI thread — windows flash up and must
  be left open (guide 2.6).
- `--audio-datei` is blocked: the reference generates its audio itself
  (guide 2.7). More dynamics are available through `--audio-muster musik`.
- **Pixel equality is not attainable here** (D3D9 against GL, and the
  original core is timed by the WALL CLOCK). The verdict is given on the montage; the
  numbers put it into context.
"""
import argparse
import json
import time
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import numpy as np
from PIL import Image

for _stream in (sys.stdout, sys.stderr):
    if hasattr(_stream, "reconfigure"):
        _stream.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).parent
REPO = (ROOT / "../../..").resolve()
# Shared building blocks (S81): start without a console window, formats
sys.path.insert(0, str(ROOT.parent))
import measurement_run  # noqa: E402
LUMI_EXE = (REPO / "out/build/windows-ninja-release-clang/exec/"
            "MilkdropStandalone/bin/Release/MilkdropStandalone.exe").resolve()
REF_EXE = (REPO / "tools/MilkdropRef/build/Release/MilkdropRef.exe").resolve()
ASSET = (REPO / "asset/Milkdrop3").resolve()
DEFAULT_PRESETS = (REPO / "asset/presets/milkdrop").resolve()

# Thresholds. Deliberately more generous than for AVS: there two
# software rasterizers stand side by side, here D3D9 against OpenGL — texture
# filtering and rounding alone separate the sides visibly without any
# porting error.
# --zufall-lumiviz (S80): set by main(), run_ref passes it on
RANDOM_LUMIVIZ = False
# --fortsetzen (S81): take over existing images with a matching companion file
CONTINUE_RUN = False

OK_MAE = 0.08
FINDING_MAE = 0.15


# "Dead" here REALLY means black, not "dark". The first version took
# lumaMax < 0.05 and modalFrac > 0.995 — with that `Starfield` with MAE 0.002
# stood in the list as a FINDING, because one side was just below and the other just
# above the threshold (S75). A verdict at the edge of a threshold is not a
# verdict. A real "one side does not draw" finding therefore needs TWO
# conditions: one side practically black AND the other clearly bright.
DEAD_MAX = 0.02
ALIVE_MAX = 0.20
# Start-up of the reference (S81): mean below this share of a later,
# bright marker — see form_verdict()
START_UP_SHARE = 0.10


def is_dead(m: dict) -> bool:
    """Image without usable content — practically black."""
    return m["lumaMax"] < DEAD_MAX


def key_figures(img: np.ndarray) -> dict:
    lum = 0.2126 * img[..., 0] + 0.7152 * img[..., 1] + 0.0722 * img[..., 2]
    quant = (img * 15).astype(np.uint8).reshape(-1, 3)
    _, counts = np.unique(quant, axis=0, return_counts=True)
    return {
        "lumaMean": float(lum.mean()),
        "lumaMax": float(lum.max()),
        "modalFrac": float(counts.max() / quant.shape[0]),
    }


def build_ref_root(target_path: Path) -> Path:
    """Create `<target_path>/data` + `<target_path>/textures` + `<target_path>/presets`.

    The original core looks for its data file under `<presetordner>/../data/`
    and otherwise aborts with `FEHLER: PluginInitialize` (guide 2.5).
    `sprites/` and `textures/` come along because MilkdropRef sets
    `m_szMilkdrop2Path` to the grandparent folder of the preset.
    """
    target_path.mkdir(parents=True, exist_ok=True)
    for part in ("data", "textures", "sprites"):
        source = ASSET / part
        if source.is_dir() and not (target_path / part).exists():
            shutil.copytree(source, target_path / part)
    presets = target_path / "presets"
    presets.mkdir(exist_ok=True)
    return presets


# --- Graphics card and shader levels (S81) -----------------------------------------------
# Reference and program under test run on the SAME card; every start checks that by
# its log line. The expected value is the id from messlauf.KARTEN — default
# 4090 (entry set permanently), `--karte 610m` switches both exes for the
# run. The probes start the reference through start_ref() and are thereby
# covered as well.
EXPECTED_CARD = measurement_run.CARDS["4090"][0]
MD2_PS = {0: "keine", 2: "ps_2_0", 3: "ps_2_x", 4: "ps_3_0", 5: "ps_4_0"}
CARDS_SEEN: dict[str, set] = {}   # Tool -> adapters seen (report)
LAST_REF_SHADERS: dict | None = None  # Shader finding of the last reference run
LAST_REF_ADAPTER = ""
# Cards that silently do NOT draw ps_3_0 together with vs_1_1 (the core
# always compiles vertex shaders as vs_1_1, plugin.cpp:3350). The levels
# themselves look inconspicuous there (card ps_3_0, shaders compiled) — only
# the image stays black. Proven S81: Radeon 610M (Helix, Beauty,
# Starfield-edit), the 4090 draws them.
PS3_WITH_VS11_BLACK = ("610M",)


class CardError(RuntimeError):
    """A tool ran on the wrong card — the whole run is invalid."""


def check_card(who: str, adapter: str | None) -> None:
    if adapter is None:
        raise CardError(f"{who}: keine Adapter-Zeile im Log — Karte unbekannt")
    CARDS_SEEN.setdefault(who, set()).add(adapter.strip())
    if EXPECTED_CARD not in adapter:
        raise CardError(
            f"{who} lief auf '{adapter.strip()}', erwartet '{EXPECTED_CARD}' "
            "— GPU-Eintrag (UserGpuPreferences) pruefen; Store-Python?")


def start_ref(arguments: list, **kw) -> subprocess.CompletedProcess:
    """Start MilkdropRef (without a console) and check the card. The only
    place that starts the reference — the harness and the probes use it."""
    measurement_run.check_python()
    kw.setdefault("capture_output", True)
    kw.setdefault("text", True)
    kw.setdefault("encoding", "utf-8")
    kw.setdefault("errors", "replace")
    proc = measurement_run.run([str(REF_EXE)] + [str(a) for a in arguments], **kw)
    m = re.search(r"\[MilkdropRef\] Adapter: (.*)", proc.stdout or "")
    check_card("MilkdropRef", m.group(1) if m else None)
    global LAST_REF_ADAPTER
    LAST_REF_ADAPTER = m.group(1).strip()
    return proc


def read_shaders(stdout: str) -> dict | None:
    """"Shader: karte K, max M, Preset warp W comp C, warp ok comp ok" →
    levels and finding. `problem` is set if the preset demands more
    than the core uses or the card can do, or if a shader is missing — then
    the reference does not draw the original, and there is no verdict."""
    m = re.search(r"Shader: karte (\d+), max (\d+), Preset warp (\d+) comp (\d+), "
                  r"warp (\w+) comp (\w+)", stdout or "")
    if not m:
        return None
    karte, mx, warp, comp = (int(m.group(i)) for i in range(1, 5))
    problem = []
    if max(warp, comp) > mx:
        problem.append(f"Preset {MD2_PS.get(max(warp, comp))} > genutzt {MD2_PS.get(mx)}")
    if mx > karte:
        problem.append(f"genutzt {MD2_PS.get(mx)} > Karte {MD2_PS.get(karte)}")
    for part, ok in (("warp", m.group(5)), ("comp", m.group(6))):
        if ok != "ok" and ((warp if part == "warp" else comp) > 0):
            problem.append(f"{part}-Shader fehlt")
    if max(warp, comp) >= 4 and any(k in LAST_REF_ADAPTER for k in PS3_WITH_VS11_BLACK):
        problem.append(f"ps_3_0 mit vs_1_1 zeichnet auf '{LAST_REF_ADAPTER}' nicht "
                       "(--karte 4090)")
    return {"karte": karte, "max": mx, "warp": warp, "comp": comp,
            "text": f"w{warp}/c{comp} ≤{mx} (Karte {karte})",
            "problem": "; ".join(problem)}


def run_ref(milk: Path, frames: int, size: str, out: Path, refroot: Path,
            pattern: str, silence: bool, timeout: int,
            seed: int = 0) -> Path:
    """Render MilkdropRef (separate process); returns the BMP path."""
    target_presets = build_ref_root(refroot)
    duplicate = target_presets / milk.name
    if not duplicate.exists() or duplicate.stat().st_mtime < milk.stat().st_mtime:
        shutil.copy2(milk, duplicate)
    extra = ["--audio-muster", pattern] if pattern != "klassisch" else []
    if silence:
        extra.append("--silence")
    extra += ["--saat", hex(seed)]
    # S80: same randomness as LumiViz (noise textures, rand_preset/rot_*,
    # EEL rand stream from process start) — otherwise the comparison measures the dice
    if RANDOM_LUMIVIZ:
        extra.append("--zufall-lumiviz")
    out.mkdir(parents=True, exist_ok=True)
    global LAST_REF_SHADERS
    bmp = out / f"{milk.stem}_ref.bmp"
    companion = out / f"{milk.stem}_ref.json"
    # --fortsetzen (S81): take over a marker already rendered — but only if
    # its companion file names the same card (otherwise it would be a mix of cards)
    if CONTINUE_RUN and bmp.exists() and companion.exists():
        info = json.loads(companion.read_text(encoding="utf-8"))
        if EXPECTED_CARD in info.get("adapter", ""):
            CARDS_SEEN.setdefault("MilkdropRef", set()).add(info["adapter"])
            LAST_REF_SHADERS = info.get("shader")
            buffer = tuple(info["puffer"]) if info.get("puffer") else None
            return bmp, info.get("stumm", False), buffer
    proc = start_ref(
        [duplicate, "--frames", frames, "--size", size, "--out", out] + extra,
        timeout=timeout)
    LAST_REF_SHADERS = read_shaders(proc.stdout)
    if not bmp.exists():
        raise RuntimeError(f"MilkdropRef rc={proc.returncode}, BMP is missing\n"
                           f"{proc.stdout}{proc.stderr}")
    # Rule 8: the reference is itself a measuring device. If it could not load the
    # preset, the core drops into its preset browser and draws a
    # directory overlay — any number against that would be nonsense (finding S75).
    muted = "PRESET-NICHT-GELADEN" in (proc.stdout or "")
    # Also read the buffer size of the reference. If it differs from ours, the
    # SAME seed yields different start images — and because MilkDrop feeds back,
    # that carries through all frames: a false finding on every preset
    # (Patrik's question, S75). The caller then aborts the seed comparison.
    buffer = None
    m = re.search(r"Feedback-Puffer: (\d+)x(\d+)", proc.stdout or "")
    if m:
        buffer = (int(m.group(1)), int(m.group(2)))
    # Companion file for --fortsetzen: what otherwise was only in the log
    companion.write_text(json.dumps({
        "adapter": LAST_REF_ADAPTER, "shader": LAST_REF_SHADERS,
        "stumm": muted, "puffer": list(buffer) if buffer else None}),
        encoding="utf-8")
    return bmp, muted, buffer


def run_lumi(milk: Path, frames: int, size: str, out: Path, pattern: str,
             silence: bool, timeout: int, seed: int = 0) -> Path:
    """Render MilkdropStandalone (separate process); returns the PNG path.

    `seed` controls the cold-start seed — the SAME value goes to `MilkdropRef
    --saat`, so that both sides begin in the same start state. 0 = seedless,
    i.e. the cold start of the original (which explicitly zeroes the buffer in the
    first frame, `milkdropfs.cpp`).
    """
    env = dict(os.environ)
    env["QT_ENABLE_HIGHDPI_SCALING"] = "0"  # logical == physical pixels
    seed_args = []
    if seed == 0:
        env["LUMIVIZ_MILKDROP_NOSEED"] = "1"
    else:
        # CAUTION: the standalone sets `LUMIVIZ_MILKDROP_NOSEED` ITSELF
        # as long as `--seed` is missing (main.cpp: seedless is its contract since S64).
        # An env variable alone therefore has no effect — only the flag
        # enables the seed, the variable then selects the start value.
        # (S75: without the flag three "different" seeds were bit-identical.)
        env.pop("LUMIVIZ_MILKDROP_NOSEED", None)
        env["LUMIVIZ_MILKDROP_SEED"] = hex(seed)
        seed_args = ["--seed"]
    extra = ["--audio-muster", pattern] if pattern != "klassisch" else []
    if silence:
        extra.append("--silence")
    out.mkdir(parents=True, exist_ok=True)
    png = out / f"{milk.stem}_auto.png"
    companion = out / f"{milk.stem}_auto.json"
    if CONTINUE_RUN and png.exists() and companion.exists():
        info = json.loads(companion.read_text(encoding="utf-8"))
        if EXPECTED_CARD in info.get("renderer", ""):
            CARDS_SEEN.setdefault("MilkdropStandalone", set()).add(info["renderer"])
            return png
    # --fps-grenze 60 (S81): otherwise the program under test is coupled to the 240 Hz
    # screen — four times the load for no benefit; the image depends only on the
    # frame number. The reference runs at 60 anyway (max_fps_w).
    proc = measurement_run.run(
        [str(LUMI_EXE), str(milk), "--auto", "--frames", str(frames),
         "--size", size, "--out", str(out), "--fps-grenze", "60"]
        + extra + seed_args,
        capture_output=True, text=True, encoding="utf-8", errors="replace",
        timeout=timeout, env=env)
    # Same card as the reference (S81): "GL initialisiert: <Version> | <Renderer>"
    m = re.search(r"GL initialisiert: .*\| (.*)", proc.stdout or "")
    check_card("MilkdropStandalone", m.group(1) if m else None)
    if not png.exists():
        raise RuntimeError(f"MilkdropStandalone rc={proc.returncode}, PNG is missing\n"
                           f"{proc.stdout}{proc.stderr}")
    companion.write_text(json.dumps({"renderer": m.group(1).strip()}), encoding="utf-8")
    return png


def load_rgb(path: Path) -> np.ndarray:
    return np.asarray(Image.open(path).convert("RGB"), dtype=np.float64) / 255.0


def montage(ref: np.ndarray, lumi: np.ndarray, out_png: Path) -> None:
    """ref | lumiviz | absdiff (diff amplified 4x)."""
    diff = np.clip(np.abs(ref - lumi) * 4.0, 0.0, 1.0)
    gap = np.ones((ref.shape[0], 4, 3)) * 0.5
    Image.fromarray(
        (np.concatenate([ref, gap, lumi, gap, diff], axis=1) * 255)
        .astype(np.uint8)).save(out_png)


def form_verdict(markers: list[dict]) -> tuple[str, str]:
    """Verdict per preset from the frame markers. Returns (verdict, reason).

    The EARLIEST marker weighs most: there the phase offset is still
    small, but a real error is already present (calibration plan 0.2).
    """
    if not markers:
        return "FEHLER", "keine Marke gemessen"
    early = markers[0]
    # The reference could not load the preset -> there is nothing to measure.
    if any(m["ref_stumm"] for m in markers):
        return "REF-STUMM", ("MilkdropRef hat das Preset nicht geladen — "
                             "kein Referenzbild, kein Urteil")
    # S81: if the preset demands a higher shader level than the core uses or the
    # card can do (or if a shader is missing), the reference does not draw the
    # original — that is how Helix & co. stayed black on the 610M
    for m in markers:
        sh = m.get("ref_shader")
        if sh and sh["problem"]:
            return "REF-SHADER", f"Referenz-Shader: {sh['problem']} — kein Urteil"
    # If NEITHER side shows anything, the probe tests nothing. That is explicitly
    # not a pass: an unfit test bench looks like a green one.
    if all(m["tot_ref"] and m["tot_lumi"] for m in markers):
        return "BEIDE-STUMM", ("beide Seiten zeichnen nichts — kein Urteil "
                               "moeglich, Preset oder Anregung pruefen")
    # One side dead, the other not — that is always a finding, regardless
    # of the metric: a black image against a drawn one can have a
    # small MAE (rule 5 of the calibration rules).
    # START-UP: the original core needs some frames until anything at all is in the
    # image — with `Starfield` it is still black in frame 10 and gives MAE 0.005 from
    # frame 30 on. A marker at which the reference does not draw yet
    # is not a measurement but its warm-up phase; listing it as a finding
    # turns the test run into a list of false findings (S75:
    # 0/19 OK in the first pass). It is discarded only if a LATER
    # marker shows that the reference draws afterwards — if it stays silent
    # throughout, the difference is real.
    # Sharpened in S81: not only "dead" (lumaMax < DEAD_MAX) counts as start-up,
    # but also ALMOST black — `Playaround` 4:3 f10: mean 0.0000, max
    # 0.023, just above DEAD_MAX, afterwards mean 0.33. Start-up means: the
    # reference is not bright here AND its mean is below START_UP_SHARE
    # of a LATER bright marker. Twisted (f10 30 % of f30) and Rock The
    # House (42 %), on the other hand, already draw — there the marker stays a measurement.
    evaluated = []
    for i, m in enumerate(markers):
        if not m["hell_ref"] and any(
                x["hell_ref"] and m["ref_mean"] < START_UP_SHARE * x["ref_mean"]
                for x in markers[i + 1:]):
            continue  # Start-up of the reference
        evaluated.append(m)
    if not evaluated:
        return "PRUEFEN", "nur Anlaufphase gemessen — spaeter messen"
    discarded = len(markers) - len(evaluated)
    start_up = (f" (Frame {markers[0]['frames']} verworfen: Anlauf der Referenz)"
              if discarded else "")
    markers, early = evaluated, evaluated[0]

    for m in markers:
        if m["tot_ref"] and m["hell_lumi"]:
            return "BEFUND", (f"bei Frame {m['frames']} zeichnet die Referenz "
                              f"nicht, wir schon{start_up}")
        if m["tot_lumi"] and m["hell_ref"]:
            return "BEFUND", (f"bei Frame {m['frames']} zeichnet LumiViz "
                              f"nicht, die Referenz schon{start_up}")
    if early["mae"] > FINDING_MAE:
        return "BEFUND", (f"schon Frame {early['frames']}: "
                          f"MAE {early['mae']:.3f}{start_up}")
    if all(m["mae"] <= OK_MAE for m in markers):
        return "OK", start_up.strip()
    if early["mae"] <= OK_MAE:
        return "PRUEFEN", (f"Frame {early['frames']} gruen "
                           f"({early['mae']:.3f}), spaeter nicht — "
                           f"Phasenversatz oder echter Fehler, Montage ansehen"
                           f"{start_up}")
    return "PRUEFEN", f"Frame {early['frames']}: MAE {early['mae']:.3f}{start_up}"


def spread(images: dict, saaten: list, markers: list, idx: int) -> float:
    """How much ONE side changes when only the start value changes.

    @param idx  0 = reference, 1 = LumiViz.
    """
    value_list = []
    for n in markers:
        present = [images[(s, n)][idx] for s in saaten if (s, n) in images]
        for a, b in zip(present, present[1:]):
            value_list.append(float(np.abs(a - b).mean()))
    return max(value_list) if value_list else 0.0


def total_verdict(per_seed: dict, images: dict, saaten: list,
                 markers: list) -> tuple:
    """Summarizes the seed runs — including the question of start dependence.

    The core of the seed series (Patrik's requirement, S75): a single start value
    only answers "do the images match for this one noise pattern". Only
    several show **whether the preset has a stable image at all**. If one
    side scatters more across the start values than the two renderers
    deviate from each other, one is measuring the start state instead of the render path — then
    the preset is simply not pixel-comparable (the dark class from S67,
    measured here instead of assumed).
    """
    if not per_seed:
        return "FEHLER", "nichts gemessen"
    judge = [per_seed[s][0] for s in saaten if s in per_seed]

    if len(saaten) > 1:
        str_ref = spread(images, saaten, markers, 0)
        str_lumi = spread(images, saaten, markers, 1)
        difference = max(
            (w["mae"] for s in per_seed for w in per_seed[s][2]), default=0.0)
        if max(str_ref, str_lumi) > max(difference, OK_MAE):
            return "STARTABHAENGIG", (
                f"Streuung ueber die Startwerte (Ref {str_ref:.3f} / "
                f"LumiViz {str_lumi:.3f}) uebertrifft den Unterschied der "
                f"Renderer ({difference:.3f}) — kein Treue-Urteil moeglich")

    # Otherwise the worst single verdict, with the start value that triggers it.
    rank = ["FEHLER", "REF-STUMM", "REF-SHADER", "BEFUND", "PRUEFEN",
            "BEIDE-STUMM", "OK"]
    worst = min(judge, key=lambda u: rank.index(u) if u in rank else 0)
    for s in saaten:
        if s in per_seed and per_seed[s][0] == worst:
            reason = per_seed[s][1]
            extra_part = f" [Saat 0x{s:X}]" if len(saaten) > 1 else ""
            return worst, (reason + extra_part if reason else extra_part.strip())
    return worst, ""


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("presets", nargs="*", type=Path)
    ap.add_argument("--presets", dest="preset_dir", type=Path, default=None,
                    help="compare a whole folder (default: the 19 "
                         "bundled ones from asset/presets/milkdrop)")
    ap.add_argument("--frames", default="10,30,120",
                    help="frame marks per preset (comma). Early ones weigh more: "
                         "the phase offset is still small there")
    ap.add_argument("--size", default="640x480")
    ap.add_argument("--formate", default=None,
                    help="S81: the same comparison in several formats, plus "
                         "formate.md with a format verdict (FORMATABHAENGIG). "
                         "Building blocks, comma: aspekt (1:1, 4:3, 16:9, 3.4:1, "
                         "3:4 portrait at ~equal pixel count), monitor (physical "
                         "size of the monitor from LUMIVIZ_REF_BILDSCHIRM), "
                         "monitor:DISPLAYn, WxH. Replaces --size")
    ap.add_argument("--audio-muster", default="klassisch",
                    choices=["klassisch", "musik"],
                    help="synthetic signal; both sides include the same "
                         "SynthAudio.hpp, the comparison stays valid")
    ap.add_argument("--silence", action="store_true",
                    help="null signal (starvation test: what does a preset draw "
                         "without sound)")
    # S81: MilkdropRef now feeds in the seed BEFORE the first warp (previously
    # one frame too late); seeded runs are thereby comparable. Caveat:
    # the display of the reference samples its buffer stretched by 1 px and
    # bilinearly — sharp seed noise appears blurred there
    # (seed probe: MAE ~0.2 with an identical buffer). Judge early markers of seeded
    # runs on the montage therefore.
    ap.add_argument("--saaten", default="0,0x5EED63",
                    help="start values of the feedback buffer (comma), set on BOTH "
                         "sides. 0 = without seed (cold start of the "
                         "original), 0x5EED63 = app default. More values "
                         "show whether a preset has an image at all that is "
                         "independent of the start state")
    ap.add_argument("--timeout", type=int, default=180, help="seconds per run")
    ap.add_argument("--zufall-lumiviz", action="store_true",
                    help="reference draws random numbers like LumiViz (MilkdropRef --zufall-lumiviz, "
                         "S80): noise textures, rand_preset/rot_*, EEL rand from "
                         "process start. Only this makes presets with randomness comparable")
    ap.add_argument("--out", type=Path, default=REPO / "out/milkref_compare")
    ap.add_argument("--fortsetzen", action="store_true",
                    help="S81: resume a cancelled run with the same --out — "
                         "marks whose images including the companion file (same card) "
                         "already exist are taken over instead of rendered again")
    ap.add_argument("--karte", default="4090", choices=sorted(measurement_run.CARDS),
                    help="S81: graphics card for reference AND test subject (both "
                         "the same). 4090 = default; 610m if needed — the run "
                         "switches both exes over and back afterwards. On the 610M "
                         "the core does not draw ps_3_0 presets (REF-SHADER "
                         "or black)")
    ap.add_argument("--kerne", default="alle", choices=measurement_run.CORES_CHOICE,
                    help="S82: restrict reference AND test subject to one CCD "
                         "(affinity, inherited by the tools). ccd2 = use the "
                         "cool CCD — otherwise Windows puts the load on "
                         "the preferred cores of CCD1. Default: alle")
    args = ap.parse_args()
    global RANDOM_LUMIVIZ, CONTINUE_RUN
    RANDOM_LUMIVIZ = args.zufall_lumiviz
    CONTINUE_RUN = args.fortsetzen

    for exe, name in ((REF_EXE, "MilkdropRef (tools/MilkdropRef, -A Win32)"),
                      (LUMI_EXE, "MilkdropStandalone (build-ninja-release-clang)")):
        if not exe.exists():
            print(f"ERROR: {name} is missing: {exe}")
            return 2

    presets = [p for p in args.presets if p.suffix.lower() == ".milk"]
    for p in args.presets:
        if p.is_dir():
            presets += sorted(p.rglob("*.milk"))
    if not presets:
        source = args.preset_dir or DEFAULT_PRESETS
        # recursive: the bundled ones are in a collection subfolder
        presets = sorted(Path(source).rglob("*.milk"))
    if not presets:
        print("ERROR: no .milk presets found")
        return 2

    markers = [int(f) for f in str(args.frames).split(",") if f.strip()]
    saaten = [int(s, 0) for s in str(args.saaten).split(",") if s.strip()]
    out: Path = args.out.resolve()

    # Card (S81): set both exes to the same card for the run, then
    # restore the previous entry; every start checks its
    # adapter. Wrong card = whole run invalid → abort instead of numbers.
    measurement_run.check_python()
    global EXPECTED_CARD
    try:
        out.mkdir(parents=True, exist_ok=True)
        # A separate file per start — otherwise nvidia-smi overwrites the history
        # of an aborted run as soon as --fortsetzen starts
        log_file = out / f"gpu_protokoll_{time.strftime('%Y%m%d_%H%M%S')}.csv"
        with measurement_run.karte(args.karte, [REF_EXE, LUMI_EXE]) as id_, \
                measurement_run.kerne(args.kerne) as cores_text, \
                measurement_run.keep_awake(), \
                measurement_run.gpu_log(log_file) as log:
            EXPECTED_CARD = id_
            print(f"Card: {args.karte} (reference and test subject) — cores: {cores_text}"
                  + (f" — GPU log: {log_file.name}" if log else ""),
                  flush=True)
            return compare(presets, markers, saaten, args, out)
    except CardError as e:
        print(f"CANCELLED: {e}", flush=True)
        return 3


def compare(presets: list, markers: list, saaten: list, args, out: Path) -> int:
    """One format (`--size`) or several (`--formate`) — return value = exit code."""
    if not args.formate:
        _, error_text = run_name(presets, args.size, markers, saaten, args, out)
        return 1 if error_text else 0

    # --formate (S81): the same comparison per format, then ONE report that
    # puts the formats side by side (measurement_run.py explains the series)
    try:
        formate = measurement_run.resolve_formats(args.formate)
    except ValueError as e:
        print(f"ERROR: {e}")
        return 2
    results = {}
    error_text = 0
    for label, image_size in formate:
        print(f"\n=== Format {label} ({image_size})", flush=True)
        rows, f = run_name(presets, image_size, markers, saaten, args, out / image_size)
        error_text += f
        results[image_size] = {z[0]: z for z in rows}
    format_report(presets, formate, results, saaten, out)
    return 1 if error_text else 0


def early_mae(per_seed: dict, saaten: list) -> float | None:
    """MAE of the earliest marker at the first start value (None = not measured)."""
    for s in saaten:
        if s in per_seed and per_seed[s][2]:
            return per_seed[s][2][0]["mae"]
    return None


def format_report(presets: list, formate: list, results: dict, saaten: list,
                  out: Path) -> None:
    """Formats side by side: verdict + earliest MAE per format, plus the
    format verdict. FORMATABHAENGIG = green in at least one format
    (<= OK_MAE), a finding in another (> FINDING_MAE) — the error
    depends on shape or size, not on the preset alone."""
    rows_md = []
    dependent_count = 0
    for milk in presets:
        cells, maes, buffer = [], [], []
        for _label, image_size in formate:
            z = results.get(image_size, {}).get(milk.stem)
            if z is None:
                cells.append("–")
                continue
            _stem, per_seed, verdict, _reason = z
            mae = early_mae(per_seed, saaten)
            cells.append(f"{verdict} {mae:.3f}" if mae is not None else verdict)
            if mae is not None and verdict not in ("FEHLER", "REF-STUMM", "REF-SHADER",
                                                  "BEIDE-STUMM"):
                maes.append(mae)
            for s in saaten:
                for w in (per_seed[s][2] if s in per_seed else []):
                    pr = w.get("puffer_ref")
                    if pr and tuple(pr) != tuple(w["puffer_lumi"]):
                        buffer.append(f"{image_size}: Ref-Puffer {pr[0]}x{pr[1]}")
        if len(maes) >= 2 and min(maes) <= OK_MAE and max(maes) > FINDING_MAE:
            fu, dependent_count = "FORMATABHAENGIG", dependent_count + 1
        elif len(maes) >= 2:
            fu = f"Spanne {max(maes) - min(maes):.3f}"
        else:
            fu = "–"
        hint = "; ".join(sorted(set(buffer)))
        rows_md.append(f"| {milk.stem} | " + " | ".join(cells)
                         + f" | {fu} | {hint} |")
        print(f"  {fu:16s} {milk.stem}  " + " · ".join(cells), flush=True)
    report_text = out / "formate.md"
    with report_text.open("w", encoding="utf-8") as f:
        f.write("# MilkdropRef-Vergleich über Formate\n\n")
        f.write("Je Zelle: Urteil des Einzellaufs und MAE der frühesten Marke "
                "(erster Startwert). **FORMATABHAENGIG** = in einem Format grün "
                f"(≤ {OK_MAE}), in einem anderen Befund (> {FINDING_MAE}): der "
                "Fehler hängt an Form oder Größe. Einzelberichte je Format in "
                "den Unterordnern.\n\n")
        f.write("| Preset | " + " | ".join(f"{b} ({g})" for b, g in formate)
                + " | Format-Urteil | Puffer |\n")
        f.write("|---" * (len(formate) + 3) + "|\n")
        f.write("\n".join(rows_md) + "\n")
    print(f"\nFormat report: {report_text} — {dependent_count} format-dependent")


def run_name(presets: list, size: str, markers: list, saaten: list, args,
         out: Path) -> tuple[list, int]:
    """ONE comparison run in ONE format; writes report.md.

    @return (rows, errors) — rows = [(stem, per_seed, verdict, reason)].
    """
    # The reference root (copy of data/textures/sprites) is shared by all
    # formats — it does not depend on the size
    refroot = args.out.resolve() / "_refwurzel"
    (out / "montage").mkdir(parents=True, exist_ok=True)

    rows = []
    error_text = 0
    for milk in presets:
        per_seed = {}       # seed -> (verdict, reason, values)
        images = {}        # (seed, marker) -> (ref_img, lumi_img)
        verdict, reason = "FEHLER", ""
        try:
            for seed in saaten:
                value_list = []
                for n in markers:
                    ref_bmp, ref_muted, ref_buffer = run_ref(
                        milk, n, size, out / f"ref_s{seed:x}_f{n}",
                        refroot, args.audio_muster, args.silence,
                        args.timeout, seed)
                    ref_img = load_rgb(ref_bmp)
                    lumi_img = load_rgb(run_lumi(
                        milk, n, size, out / f"lumi_s{seed:x}_f{n}",
                        args.audio_muster, args.silence, args.timeout, seed))
                    if ref_img.shape != lumi_img.shape:
                        raise RuntimeError(
                            f"Sizes differ: ref{ref_img.shape} vs "
                            f"lumi{lumi_img.shape} — DPI scaling?")
                    # The seed is only valid if BOTH feedback buffers are the same
                    # size — otherwise the same seed yields different
                    # start images and every preset reports a false finding.
                    if seed != 0 and ref_buffer is not None:
                        ours = (lumi_img.shape[1], lumi_img.shape[0])
                        if ref_buffer != ours:
                            raise RuntimeError(
                                f"Feedback buffers differ: reference "
                                f"{ref_buffer[0]}x{ref_buffer[1]} vs "
                                f"{ours[0]}x{ours[1]} — not comparable "
                                "with a seed")
                    kr, kl = key_figures(ref_img), key_figures(lumi_img)
                    value_list.append({
                        "frames": n,
                        "mae": float(np.abs(ref_img - lumi_img).mean()),
                        "d_mean": float(abs(kr["lumaMean"] - kl["lumaMean"])),
                        "tot_ref": is_dead(kr),
                        "tot_lumi": is_dead(kl),
                        "hell_ref": kr["lumaMax"] > ALIVE_MAX,
                        "hell_lumi": kl["lumaMax"] > ALIVE_MAX,
                        "ref_mean": kr["lumaMean"],
                        "ref_stumm": ref_muted,
                        "ref_shader": LAST_REF_SHADERS,
                        # S81: the core rounds odd edges (734 -> 736);
                        # the format report states that per format
                        "puffer_ref": ref_buffer,
                        "puffer_lumi": (lumi_img.shape[1], lumi_img.shape[0]),
                    })
                    images[(seed, n)] = (ref_img, lumi_img)
                    montage(ref_img, lumi_img,
                            out / "montage" / f"{milk.stem}_s{seed:x}_f{n}.png")
                per_seed[seed] = form_verdict(value_list) + (value_list,)
            verdict, reason = total_verdict(per_seed, images, saaten, markers)
        except CardError:
            raise  # wrong card: do not go on per preset, the whole run is invalid
        except Exception as e:  # noqa: BLE001 — go on with the next preset
            error_text += 1
            verdict, reason = "FEHLER", str(e).splitlines()[0]
        rows.append((milk.stem, per_seed, verdict, reason))
        numbers = " · ".join(
            f"s{seed:x}:" + ",".join(f"{w['mae']:.3f}" for w in per_seed[seed][2])
            for seed in saaten if seed in per_seed)
        print(f"  {verdict:14s} {milk.stem}  {numbers}"
              f"{'  — ' + reason if reason else ''}")

    report = out / "report.md"
    with report.open("w", encoding="utf-8") as f:
        f.write(f"# MilkdropRef-Vergleich — Marken {markers}, {size}, "
                f"Muster {args.audio_muster}\n\n")
        f.write("Ein Prozess je Preset, Marke und Startwert (Aufgabe 1 des "
                "Kalibrier-Plans). Urteil an der Montage, Zahlen ordnen ein.\n\n")
        f.write("Startwerte: " + ", ".join(f"`0x{s:X}`" for s in saaten)
                + " — auf BEIDEN Seiten gesetzt (`--saat` bzw. "
                  "`LUMIVIZ_MILKDROP_SEED`). `0x0` ist der Kaltstart des "
                  "Originals: der Kern nullt den Feedback-Puffer im ersten "
                  "Frame ausdruecklich.\n\n")
        f.write("`STARTABHAENGIG` heisst: das Bild haengt staerker am "
                "Startzustand als die Renderer voneinander abweichen — dort "
                "ist kein Treue-Urteil zu holen.\n\n")
        # S81: card of both sides (checked) and shader levels of the reference
        f.write(f"Karte `{args.karte}` — gesehen: " + "; ".join(
            f"{who}: {', '.join(sorted(a))}" for who, a in sorted(CARDS_SEEN.items()))
            + ". Shader-Spalte: Preset-Stufen warp/comp ≤ vom Kern genutzt "
              "(Karte kann) — 2 = ps_2_0, 3 = ps_2_x, 4 = ps_3_0. "
              "`REF-SHADER` = die Referenz zeichnet nicht das Original.\n\n")
        header = [f"MAE 0x{s:X} f{n}" for s in saaten for n in markers]
        f.write("| Preset | " + " | ".join(header) + " | Shader Ref | Urteil | Anmerkung |\n")
        f.write("|---" * (len(header) + 4) + "|\n")
        for stem, per_seed, verdict, reason in rows:
            columns = []
            shader = "–"
            for s in saaten:
                maes = ({w["frames"]: w["mae"] for w in per_seed[s][2]}
                        if s in per_seed else {})
                columns += [f"{maes[n]:.3f}" if n in maes else "–"
                            for n in markers]
                for w in (per_seed[s][2] if s in per_seed else []):
                    if w.get("ref_shader"):
                        shader = w["ref_shader"]["text"]
            f.write(f"| {stem} | " + " | ".join(columns)
                    + f" | {shader} | {verdict} | {reason} |\n")
        f.write("\nMontagen (ref | lumiviz | 4x-Diff): `montage/`\n")
    print(f"\nReport: {report}")
    ok = sum(1 for z in rows if z[2] == "OK")
    findings = sum(1 for z in rows if z[2] == "BEFUND")
    muted = sum(1 for z in rows if z[2] in ("REF-STUMM", "REF-SHADER", "BEIDE-STUMM"))
    print(f"{ok}/{len(rows)} OK, {findings} findings, {muted} without verdict "
          f"(silent), {error_text} errors")
    return rows, error_text


if __name__ == "__main__":
    sys.exit(main())
