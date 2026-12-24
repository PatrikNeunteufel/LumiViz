"""Reconstruct the color map characteristic curve from the probe images (S49).

The Color Map effect is an APE without source code. Instead of guessing, we measure:
`make_colormap_probes.py` renders the same color cloud once without and once with
Color Map. The complete mapping falls out of the pixel pairs (input color, output
color). Important: the curve is derived PER RENDERER — so it does not matter if the
color cloud itself is drawn minimally differently.

  python analyse_colormap.py            # renders both sides and compares
"""
import sys
from pathlib import Path

import numpy as np
from PIL import Image

# Console to UTF-8: preset names contain non-ASCII, cp1252 would throw an
# exception on output and take the run down with it (finding S50).
for _stream in (sys.stdout, sys.stderr):
    if hasattr(_stream, "reconfigure"):
        _stream.reconfigure(encoding="utf-8", errors="replace")

ROOT = Path(__file__).parent
# Shared building blocks (S81): start without a console window
sys.path.insert(0, str(ROOT.parent))
import measurement_run  # noqa: E402
PROBES = ROOT / "colormap_probe"
OUT = (ROOT / "../../../out/colormap_probe").resolve()
LUMI_EXE = (ROOT / "../../../out/build/windows-ninja-release-clang/exec/"
            "AvsStandalone/bin/Release/AvsStandalone.exe").resolve()
REF_EXE = (ROOT / "../../../tools/AvsRef/build/Release/AvsRef.exe").resolve()
APE_DIR = (ROOT / "../../../../VisualsPresets/avs").resolve()
SIZE = "256x256"
FRAMES = 2

KEYS = {
    "R": lambda r, g, b: r,
    "G": lambda r, g, b: g,
    "B": lambda r, g, b: b,
    "(R+G+B)/2": lambda r, g, b: np.minimum((r + g + b) // 2, 255),
    "MAX": lambda r, g, b: np.maximum(np.maximum(r, g), b),
    "(R+G+B)/3": lambda r, g, b: (r + g + b) // 3,
}


def render_ref(name: str) -> np.ndarray:
    out = OUT / "ref"
    out.mkdir(parents=True, exist_ok=True)
    measurement_run.run([str(REF_EXE), str(PROBES / f"{name}.avs"), "--frames", str(FRAMES),
                  "--size", SIZE, "--out", str(out), "--ape-dir", str(APE_DIR)],
                 capture_output=True, text=True, timeout=300, check=True)
    return np.asarray(Image.open(out / f"{name}_avs_f{FRAMES:04d}_ref.bmp")
                      .convert("RGB")).astype(int)


def render_lumi(name: str) -> np.ndarray:
    out = OUT / "lumi"
    out.mkdir(parents=True, exist_ok=True)
    measurement_run.run([str(LUMI_EXE), str(PROBES / f"{name}.avs"), "--auto",
                  "--frames", str(FRAMES), "--size", SIZE, "--out", str(out)],
                 capture_output=True, text=True, timeout=300, check=True)
    png = next(out.glob(f"{name}_avs*.png"))
    return np.asarray(Image.open(png).convert("RGB")).astype(int)


def lut_from_pair(src: np.ndarray, dst: np.ndarray, index: np.ndarray):
    """The observed output color for each index value 0..255 (or None)."""
    table = [None] * 256
    idx = index.reshape(-1)
    out = dst.reshape(-1, 3)
    for v in range(256):
        hit = out[idx == v]
        if len(hit) == 0:
            continue
        # Ambiguity would be an error in the assumption — here it shows up
        uniq = np.unique(hit, axis=0)
        table[v] = tuple(uniq[0]) if len(uniq) == 1 else ("uneindeutig", len(uniq))
    return table


def identify_key(src: np.ndarray, dst: np.ndarray, lut) -> str:
    """Which key function explains dst from src via the known characteristic curve?"""
    r, g, b = src[..., 0], src[..., 1], src[..., 2]
    best, bestScore = "?", -1.0
    for name, fn in KEYS.items():
        idx = np.clip(fn(r, g, b), 0, 255)
        pred = np.zeros_like(dst)
        ok = np.ones(idx.shape, bool)
        for v in range(256):
            e = lut[v]
            m = idx == v
            if not m.any():
                continue
            if e is None or isinstance(e[0], str):
                ok &= ~m
                continue
            pred[m] = e
        score = float((np.all(pred == dst, axis=-1) & ok).sum()) / max(ok.sum(), 1)
        if score > bestScore:
            best, bestScore = name, score
    return f"{best} ({bestScore * 100:.1f} % erklaert)"


def main() -> None:
    if not (LUMI_EXE.exists() and REF_EXE.exists()):
        print("ERROR: AvsStandalone/AvsRef are missing")
        return 2
    print(f"Probes: {PROBES}\n")
    for side, render in (("AvsRef", render_ref), ("LumiViz", render_lumi)):
        src = render("00_rampe")
        # Characteristic curve from key0 (index = R, covers 0..255)
        dst0 = render("01_key0_ident")
        lut = lut_from_pair(src, dst0, src[..., 0])
        known = [(v, lut[v]) for v in range(256) if lut[v] is not None]
        print(f"--- {side} ---")
        print(f"  Characteristic curve black->white, {len(known)} support points measured")
        for v in (0, 1, 32, 64, 128, 200, 254, 255):
            print(f"    idx {v:3d} -> {lut[v]}")
        for key in range(6):
            dst = render(f"01_key{key}_ident")
            print(f"  key={key}: {identify_key(src, dst, lut)}")
        # Curve of the color stops (gradient ends at 140)
        dst = render("02_stops_bis140")
        lut2 = lut_from_pair(src, dst, src[..., 0])
        print("  Gradient 0/65/92/140 (key 0 = R) at selected indices:")
        for v in (0, 1, 32, 64, 65, 66, 78, 91, 92, 93, 116, 139, 140, 141, 200, 255):
            print(f"    idx {v:3d} -> {lut2[v]}")
        print()
    span_comparison()
    return 0


def span_comparison() -> None:
    """The interpolation PER SPAN WIDTH, all points — not 15 samples.

    The `04_span*` probes were created in S49 but never evaluated: the
    report above checks 15 indices, and at so few points several formulas
    cannot be told apart. Over the full segments they can (S57):

      span width 16/64/128 (powers of two)  all candidates equal, exact
      span width 255                         ONLY `(b*t)>>8` with t = d*256/span
      span width 254                         the same formula, 1 half value off
      span width 200                         144/201 — residual finding, see §1

    The residual at odd span widths looks like `floor(255*d/span) - 1`
    there, and exactly that contradicts the powers of two. Two code paths in
    the APE would be the explanation; without source code this cannot be decided.
    """
    print("--- Interpolation per span (ref against lumi, whole segment) ---")
    for span in (16, 64, 128, 200, 254, 255):
        name = f"04_span{span:03d}"
        if not (PROBES / f"{name}.avs").exists():
            print(f"  {name}: probe is missing (run make_colormap_probes.py)")
            continue
        value_list = {}
        for side_name, render in (("ref", render_ref), ("lumi", render_lumi)):
            src = render("00_rampe")
            lut = lut_from_pair(src, render(name), src[..., 0])
            value_list[side_name] = {v: int(e[0]) for v, e in enumerate(lut)
                            if e is not None and not isinstance(e[0], str)}
        shared = sorted(set(value_list["ref"]) & set(value_list["lumi"]) &
                           set(range(span + 1)))
        deviation = [v for v in shared if value_list["ref"][v] != value_list["lumi"][v]]
        character = "OK     " if not deviation else "PRUEFEN"
        print(f"  {character} span {span:3d}: {len(shared) - len(deviation)}/"
              f"{len(shared)} points equal"
              + (f", first deviation idx {deviation[0]} "
                 f"(ref {value_list['ref'][deviation[0]]}, lumi {value_list['lumi'][deviation[0]]})"
                 if deviation else ""))


if __name__ == "__main__":
    sys.exit(main())
