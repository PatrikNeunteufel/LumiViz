# -*- coding: utf-8 -*-
"""Diff harness: AvsRef (original vis_avs core) vs. AvsStandalone (LumiViz).

Renders every calibration .avs with BOTH renderers (same frames, same
size, byte-identical synthetic audio) and compares the final images:
mean RGB/luma differences plus a side-by-side montage (ref | lumiviz | diff)
per preset. Result: console table + report.md in the output directory.

Usage:
  python compare_avsref.py                     # all s* calibration presets
  python compare_avsref.py --tests             # additionally ../tests/*.avs (P presets)
  python compare_avsref.py path/to/preset.avs  # individual presets
  python compare_avsref.py --frames 120 --size 320x240 --out DIR
  python compare_avsref.py --formate aspekt,monitor  # formats side by side (S81)

Notes:
- AvsStandalone needs a VISIBLE window (rule S44) — windows
  flash up briefly. QT_ENABLE_HIGHDPI_SCALING=0 keeps logical==physical.
- Both sides detect beats themselves (original detector vs. bpm.cpp port) —
  with beat drift individual frames can deviate; judge primarily by the
  montages and the mean/max metrics.
- Presets with rand() are not bit-stable between runs.
- Both sides render NATIVELY at the requested size: AvsRef knows no
  render scale divisor, so AvsStandalone stays at `--render-scale` 1
  (default) here. The divisor of the app (tool guide, pitfall 2.2) does not
  exist in the original — comparing with it would be comparing apples and oranges.
- Tools start without a console window (S81, `../measurement_run.py`).
"""
import argparse
import hashlib
import re
import shutil
import sys
import unicodedata
from pathlib import Path

import numpy as np
from PIL import Image

# Force the console to UTF-8: the default encoding here is cp1252, and a
# preset name with "š" used to crash even the ERROR output — which took
# the WHOLE sweep down (finding S50). errors="replace" instead of a crash.
for _stream in (sys.stdout, sys.stderr):
    if hasattr(_stream, "reconfigure"):
        _stream.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).parent
# Shared building blocks (S81): start without a console window, formats. Whoever
# imports this module as `ca` starts via `ca.measurement_run.run` just the same.
sys.path.insert(0, str(ROOT.parent))
import measurement_run  # noqa: E402
LUMI_EXE = (ROOT / "../../../out/build/windows-ninja-release-clang/exec/"
            "AvsStandalone/bin/Release/AvsStandalone.exe").resolve()
REF_EXE = (ROOT / "../../../tools/AvsRef/build/Release/AvsRef.exe").resolve()
# APE collection: without --ape-dir AvsRef loads NO plugin DLLs — presets with APEs
# (Color Map, Texer, ...) would then not be comparable, because only WE render the
# effect. Default: the external preset collection, if present (S49).
APE_DIR = (ROOT / "../../../../VisualsPresets/avs").resolve()

# Verdict thresholds: deliberately coarse (GL and software rasterizers rasterize lines
# differently) — fine judgement via the montage. OK only if all three hold.
OK_DMEAN = 0.02
OK_DMAXLUMA = 0.10
OK_MAE = 0.03
# Only for the format verdict (S81): from here on a format is a finding. The
# AVS run otherwise knows only OK/PRUEFEN; twice the OK threshold, so that a
# marginal PRUEFEN next to a marginal OK does not already count as format-dependent.
# Decision Patrik a (S81): 0.06 stays until format runs show many marginal cases
# between 0.03 and 0.06 — then derive it from a measurement series.
FINDING_MAE = 0.06

STATS_RE = re.compile(
    r"mean RGB=\(([\d.]+), ([\d.]+), ([\d.]+)\), Luma min=([\d.]+) max=([\d.]+)")


def ascii_safe(avs: Path, stage: Path) -> Path:
    """Path that both renderers can safely open.

    AvsRef is an ANSI program (`main(int, char**)`): Windows converts the
    UTF-16 command line to the ANSI code page, and everything outside
    cp1252 becomes "?" — the file then simply cannot be found
    (finding S50: "06 - fšk - Wtf I'm Lost.avs"). Instead of relying on 8.3 short
    names (volumes with NtfsDisable8dot3NameCreation have none), we create
    a copy with a pure ASCII name. The hash keeps names apart that would
    only become identical through the removed characters.

    Pure ASCII paths are passed through unchanged — no copying in the
    normal case. The caller keeps the ORIGINAL PATH for the report and
    montage names; only the renderers see the copy.
    """
    if str(avs).isascii():
        return avs
    flat = unicodedata.normalize("NFKD", avs.name).encode("ascii", "ignore").decode()
    flat = re.sub(r"[^A-Za-z0-9._ -]", "", flat) or "preset.avs"
    if not flat.lower().endswith(".avs"):
        flat += ".avs"
    tag = hashlib.sha1(str(avs).encode("utf-8")).hexdigest()[:8]
    stage.mkdir(parents=True, exist_ok=True)
    dst = stage / f"{Path(flat).stem}_{tag}.avs"
    if not dst.exists():
        shutil.copy2(avs, dst)
    return dst


def run_ref(avs: Path, frames: int, size: str, out: Path, beat_period: int = 0,
            ape_dir: Path = None, tick_hz: int = 0, pattern: str = "klassisch") -> Path:
    """Render AvsRef; returns the BMP path of the last frame.

    `pattern` selects the synthetic signal (S74). Both renderers include
    the same `SynthAudio.hpp` — so the comparison stays valid in EVERY
    pattern, unlike with `--audio-datei` (real music, blocked).
    """
    extra = ["--beat-period", str(beat_period)] if beat_period > 0 else []
    if pattern != "klassisch":
        extra += ["--audio-muster", pattern]
    if tick_hz > 0:
        extra += ["--tick-hz", str(tick_hz)]
    if ape_dir and Path(ape_dir).is_dir():
        extra += ["--ape-dir", str(ape_dir)]
    proc = measurement_run.run(
        [str(REF_EXE), str(avs), "--frames", str(frames), "--size", size,
         "--out", str(out)] + extra,
        capture_output=True, text=True, encoding="utf-8", errors="replace",
        timeout=300)
    if proc.returncode != 0:
        raise RuntimeError(f"AvsRef rc={proc.returncode}\n{proc.stdout}{proc.stderr}")
    base = avs.name.replace(".", "_")
    bmp = out / f"{base}_f{frames:04d}_ref.bmp"
    if not bmp.exists():
        raise RuntimeError(f"AvsRef BMP is missing: {bmp}\n{proc.stdout}")
    return bmp


def run_lumi_dir(folder: Path, frames: int, size: str, out: Path,
                 beat_period: int = 0) -> None:
    """Render a WHOLE directory in ONE process (`--auto` can do that).

    Starting the process costs about 800 ms, rendering 40 frames only about 160 ms
    (measured in S54) — whoever starts one process per preset wastes the
    bulk of the runtime on Qt and GL initialization. The images are named
    as in the single call: `<datei_mit_unterstrich>_auto.png`.
    """
    import os
    env = dict(os.environ)
    env["QT_ENABLE_HIGHDPI_SCALING"] = "0"
    extra = ["--beat-period", str(beat_period)] if beat_period > 0 else []
    out.mkdir(parents=True, exist_ok=True)
    proc = measurement_run.run(
        [str(LUMI_EXE), str(folder), "--auto", "--frames", str(frames),
         "--size", size, "--out", str(out)] + extra,
        capture_output=True, text=True, encoding="utf-8", errors="replace",
        timeout=1800, env=env)
    if proc.returncode != 0:
        raise RuntimeError(f"AvsStandalone rc={proc.returncode}\n"
                           f"{proc.stdout}{proc.stderr}")


def run_lumi(avs: Path, frames: int, size: str, out: Path, beat_period: int = 0,
             extra_args: list[str] | None = None, pattern: str = "klassisch") -> Path:
    """Render AvsStandalone --auto; returns the PNG path of the screenshot.

    `extra_args` passes further switches through — meant for probes that need a
    different test signal than the rest (`--stereo-spektrum`, S55). Whoever uses
    this is NO longer measuring against the same basis as the other runs;
    that has to be justified per probe.

    `--audio-datei` is HARD-blocked here (S74): AvsRef generates its audio
    itself, with the same formulas as the synthetic signal of the standalone. If only
    our side hears real music, two different inputs are compared — every
    number from that would be worthless, yet look just as respectable as a real one.
    """
    if any(str(a).startswith("--audio-datei") for a in (extra_args or [])):
        raise RuntimeError(
            "--audio-datei is blocked in the reference comparison: AvsRef generates "
            "its audio itself (synthetic). Real music only for showcases "
            "and visual inspection — see Kalibrier_Plan_Mitgelieferte_Presets.md, "
            "task 6.")
    import os
    env = dict(os.environ)
    env["QT_ENABLE_HIGHDPI_SCALING"] = "0"  # logical == physical pixels
    extra = ["--beat-period", str(beat_period)] if beat_period > 0 else []
    if pattern != "klassisch":
        extra += ["--audio-muster", pattern]
    extra += list(extra_args or [])
    proc = measurement_run.run(
        [str(LUMI_EXE), str(avs), "--auto", "--frames", str(frames),
         "--size", size, "--out", str(out)] + extra,
        capture_output=True, text=True, encoding="utf-8", errors="replace",
        timeout=300, env=env)
    if proc.returncode != 0:
        raise RuntimeError(f"AvsStandalone rc={proc.returncode}\n"
                           f"{proc.stdout}{proc.stderr}")
    base = avs.name.replace(".", "_")
    png = out / f"{base}_auto.png"
    if not png.exists():
        raise RuntimeError(f"AvsStandalone PNG is missing: {png}\n{proc.stdout}")
    return png


def load_rgb(path: Path) -> np.ndarray:
    return np.asarray(Image.open(path).convert("RGB"), dtype=np.float64) / 255.0


def luma(img: np.ndarray) -> np.ndarray:
    return 0.2126 * img[..., 0] + 0.7152 * img[..., 1] + 0.0722 * img[..., 2]


def compare(ref: np.ndarray, lumi: np.ndarray) -> dict:
    d = {}
    d["mean_ref"] = ref.mean(axis=(0, 1))
    d["mean_lumi"] = lumi.mean(axis=(0, 1))
    d["d_mean"] = float(np.abs(d["mean_ref"] - d["mean_lumi"]).max())
    d["d_maxluma"] = float(abs(luma(ref).max() - luma(lumi).max()))
    d["mae"] = float(np.abs(ref - lumi).mean())
    return d


def montage(ref: np.ndarray, lumi: np.ndarray, out_png: Path) -> None:
    """ref | lumiviz | absdiff (diff amplified 4x) side by side."""
    diff = np.clip(np.abs(ref - lumi) * 4.0, 0.0, 1.0)
    gap = np.ones((ref.shape[0], 4, 3)) * 0.5
    row = np.concatenate([ref, gap, lumi, gap, diff], axis=1)
    Image.fromarray((row * 255).astype(np.uint8)).save(out_png)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("presets", nargs="*", type=Path)
    ap.add_argument("--tests", action="store_true",
                    help="also compare ../tests/*.avs (P presets)")
    ap.add_argument("--frames", type=int, default=120)
    ap.add_argument("--size", default="320x240")
    ap.add_argument("--formate", default=None,
                    help="S81: the same comparison in several formats, plus "
                         "formate.md with a format verdict (FORMATABHAENGIG). "
                         "Building blocks, comma: aspekt (1:1, 4:3, 16:9, 3.4:1, "
                         "3:4 portrait at ~equal pixel count), monitor (physical "
                         "size of the monitor from LUMIVIZ_REF_BILDSCHIRM), "
                         "monitor:DISPLAYn, WxH. Replaces --size")
    ap.add_argument("--ape-dir", default=str(APE_DIR),
                    help="APE directory for AvsRef (empty = no APEs)")
    # Default 30 instead of 0 (S52): with its OWN beat detector neither of the
    # two renderers is reproducible — both detectors depend on the wall clock
    # (bpm.cpp calls GetTickCount, our BeatEstimator likewise). Measured over
    # four runs, each renderer compared with itself: with `0` we scattered
    # up to 0.21 MAE, with a forced beat we are at **0.0000** across all
    # pairings. To measure the real detector, set `0` explicitly —
    # but then the values must be collected several times.
    ap.add_argument("--beat-period", type=int, default=30,
                    help="deterministic beat every N frames (both renderers); "
                         "0 = each renderer detects by itself (NOT reproducible)")
    # Default 60 (S59): otherwise AvsRef's EEL gettime() reads the WALL CLOCK — the
    # batch renderer manages 120 frames in fractions of a second, and a preset
    # that measures its own frame rate (el-vis_hypno07: 1s counting window ->
    # moving average length) sees fps=0 instead of 60 there. Our side ticks fixed
    # at frame/60 (LuaScriptEngine::m_scriptTime) — only with the same
    # frame clock do both measure the same preset behavior.
    ap.add_argument("--tick-hz", type=int, default=60,
                    help="gettime() frame clock for AvsRef (0 = wall clock as in the "
                         "original — NOT comparable for gettime presets)")
    # S74: the synthetic signal comes in two patterns. `music` derives
    # band envelopes and a beat track from a real recording and resynthesizes
    # from them — BOTH renderers include the same SynthAudio.hpp for this,
    # so the comparison stays valid. That is something entirely
    # different from `--audio-datei` (real music, blocked in run_lumi).
    ap.add_argument("--audio-muster", default="klassisch",
                    choices=["klassisch", "musik"],
                    help="synthetic signal: klassisch (sine + beat pulse, "
                         "default) or musik (derived from a recording). "
                         "In the pattern musik the beat comes from the beat TRACK of the "
                         "template, --beat-period is not needed then")
    ap.add_argument("--out", type=Path,
                    default=ROOT / "../../../out/avsref_compare")
    args = ap.parse_args()

    for exe, name in ((REF_EXE, "AvsRef (tools/AvsRef, -A Win32 bauen)"),
                      (LUMI_EXE, "AvsStandalone (build-ninja-release-clang)")):
        if not exe.exists():
            print(f"ERROR: {name} is missing: {exe}")
            return 2

    presets = list(args.presets)
    if not presets:
        presets = sorted(ROOT.glob("s*/**/*.avs"))
        if args.tests:
            presets += sorted((ROOT / "../tests").glob("*.avs"))
    if not presets:
        print("ERROR: no presets found")
        return 2

    out: Path = args.out.resolve()
    if not args.formate:
        _, failures = run_name(presets, args.size, args, out)
        return 1 if failures else 0

    # --formate (S81): the same comparison per format, then ONE report that
    # puts the formats side by side (measurement_run.py explains the series)
    try:
        formate = measurement_run.resolve_formats(args.formate)
    except ValueError as e:
        print(f"ERROR: {e}")
        return 2
    results = {}
    failures = 0
    for label, image_size in formate:
        print(f"\n=== Format {label} ({image_size})", flush=True)
        rows, f = run_name(presets, image_size, args, out / image_size)
        failures += f
        results[image_size] = {r[0]: r for r in rows}
    format_report(presets, formate, results, out)
    return 1 if failures else 0


def format_report(presets: list, formate: list, results: dict,
                  out: Path) -> None:
    """Formats side by side: verdict + MAE per format, plus the format verdict.
    FORMATABHAENGIG = green in at least one format (MAE <= OK_MAE), a finding
    in another (MAE > FINDING_MAE) — the error depends on shape or size,
    not on the preset alone. Same logic as compare_milkref.py,
    with the AVS thresholds."""
    rows_md = []
    dependent_count = 0
    for avs in presets:
        cells, maes, hints = [], [], []
        for _label, image_size in formate:
            r = results.get(image_size, {}).get(avs.name)
            if r is None:
                cells.append("–")
                continue
            _rel, _dm, _dl, mae, verdict, reason = r
            cells.append(f"{verdict} {mae:.3f}" if mae is not None else verdict)
            if mae is not None:
                maes.append(mae)
            if reason:
                hints.append(f"{image_size}: {reason}")
        if len(maes) >= 2 and min(maes) <= OK_MAE and max(maes) > FINDING_MAE:
            fu, dependent_count = "FORMATABHAENGIG", dependent_count + 1
        elif len(maes) >= 2:
            fu = f"Spanne {max(maes) - min(maes):.3f}"
        else:
            fu = "–"
        hint = "; ".join(hints).replace("|", "/")
        rows_md.append(f"| {avs.name} | " + " | ".join(cells)
                         + f" | {fu} | {hint} |")
        print(f"  {fu:16s} {avs.name}  " + " · ".join(cells), flush=True)
    report_text = out / "formate.md"
    with report_text.open("w", encoding="utf-8") as f:
        f.write("# AvsRef-Vergleich über Formate\n\n")
        f.write("Je Zelle: Urteil des Einzellaufs und MAE des Endbilds. "
                f"**FORMATABHAENGIG** = in einem Format grün (MAE ≤ {OK_MAE}), "
                f"in einem anderen Befund (MAE > {FINDING_MAE}): der Fehler hängt "
                "an Form oder Größe. Beide Seiten rendern nativ (kein "
                "Render-Scale-Divisor). Einzelberichte je Format in den "
                "Unterordnern.\n\n")
        f.write("| Preset | " + " | ".join(f"{b} ({g})" for b, g in formate)
                + " | Format-Urteil | Hinweise |\n")
        f.write("|---" * (len(formate) + 3) + "|\n")
        f.write("\n".join(rows_md) + "\n")
    print(f"\nFormat report: {report_text} — {dependent_count} format-dependent")


def check_size(img: np.ndarray, size: str, who: str) -> None:
    """The image must have EXACTLY the requested size (S81). Otherwise the
    number would be a comparison of two other formats — report cleanly instead of measuring.
    Typical: the standalone window does not fit the monitor (Windows
    shrinks it to the work area) or high DPI scales it."""
    w, h = (int(v) for v in size.lower().split("x"))
    if img.shape[1] != w or img.shape[0] != h:
        raise RuntimeError(
            f"{who} delivered {img.shape[1]}x{img.shape[0]} instead of {w}x{h}"
            + (" — window size changed by the system (minimum width of the "
               "title bar, monitor limit)? DPI scaling?"
               if who == "AvsStandalone" else ""))


def run_name(presets: list, size: str, args, out: Path) -> tuple[list, int]:
    """ONE comparison run in ONE format; writes report.md.

    @return (rows, failures) — rows = [(name, dMean, dMaxLuma, MAE, urteil,
            grund)]; metrics None on FEHLER, grund = error text (short).
    """
    (out / "ref").mkdir(parents=True, exist_ok=True)
    (out / "lumi").mkdir(exist_ok=True)
    (out / "montage").mkdir(exist_ok=True)

    rows = []
    failures = 0
    # All formats share the ASCII copies — they do not depend on the size
    stage = args.out.resolve() / "_ascii"
    for avs in presets:
        rel = avs.name
        try:
            # ALWAYS render via the ASCII-safe path (see ascii_safe); the
            # original name is kept for report and montage.
            src = ascii_safe(avs, stage)
            ref_img = load_rgb(run_ref(src, args.frames, size, out / "ref",
                                       args.beat_period, args.ape_dir,
                                       args.tick_hz,
                                       pattern=args.audio_muster))
            lumi_img = load_rgb(run_lumi(src, args.frames, size, out / "lumi",
                                         args.beat_period,
                                         pattern=args.audio_muster))
            check_size(ref_img, size, "AvsRef")
            check_size(lumi_img, size, "AvsStandalone")
            d = compare(ref_img, lumi_img)
            mont = out / "montage" / f"{avs.stem}.png"
            montage(ref_img, lumi_img, mont)
            verdict = "OK" if (d["d_mean"] <= OK_DMEAN
                              and d["d_maxluma"] <= OK_DMAXLUMA
                              and d["mae"] <= OK_MAE) else "PRUEFEN"
            rows.append((rel, d["d_mean"], d["d_maxluma"], d["mae"], verdict, ""))
            print(f"  {verdict:7s} {rel}  dMean={d['d_mean']:.3f} "
                  f"dMaxLuma={d['d_maxluma']:.3f} MAE={d['mae']:.3f}")
        except Exception as e:  # noqa: BLE001 — carry on per preset
            failures += 1
            # Short reason for formate.md: the first two lines (rc + message)
            parts = [z.strip() for z in str(e).splitlines() if z.strip()]
            reason = " / ".join(parts[:2])[:160] or type(e).__name__
            rows.append((rel, None, None, None, "FEHLER", reason))
            print(f"  ERROR  {rel}: {e}")

    report = out / "report.md"
    with report.open("w", encoding="utf-8") as f:
        f.write(f"# AvsRef-Vergleich — {args.frames} Frames, {size}\n\n")
        f.write("| Preset | dMean | dMaxLuma | MAE | Urteil |\n|---|---|---|---|---|\n")
        for rel, dm, dl, mae, verdict, _reason in rows:
            if dm is None:
                f.write(f"| {rel} | – | – | – | {verdict} |\n")
            else:
                f.write(f"| {rel} | {dm:.3f} | {dl:.3f} | {mae:.3f} | {verdict} |\n")
        f.write("\nMontagen (ref | lumiviz | 4x-Diff): `montage/`\n")
    print(f"\nReport: {report}")
    to_check = sum(1 for r in rows if r[4] != "OK")
    print(f"{len(rows) - to_check}/{len(rows)} OK, {to_check} to check"
          f" (davon {failures} errors)")
    return rows, failures


if __name__ == "__main__":
    sys.exit(main())
