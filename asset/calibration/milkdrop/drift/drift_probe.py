# -*- coding: utf-8 -*-
"""Drift probe (S80): does a single shape flash stand still without any preset
motion? MilkdropRef (original core) against MilkdropStandalone.

`DriftSonde.milk`: no shader (PSVERSION 0), decay=1, zoom=1, warp=0, no
wave; a white shape lights up only in frames 1-3 (counter via q1).
After that NOTHING may happen in the image any more — the reference stands pixel-exact.

Finding S80 (before the fix): ours drifted exactly 0.5 px per frame to the top left
and lost 29 % of its energy by frame 120 — the D3D9 half-texel offset in the
warp mesh, a real offset under GL (Offene_Punkte §3).

Usage:   python drift_probe.py [markers]        # default 3,10,30,60,120
Output:  out/milkref_drift/ (montages per marker) + table on stdout.
Verdict: centroid drift <= 1 px and energy loss <= 5 % at the
         last marker = STEHT, otherwise DRIFTET.
"""
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE.parent))
import compare_milkref as cm  # noqa: E402

MILK = HERE / "DriftSonde.milk"
SIZE = "640x480"
OUT = cm.REPO / "out/milkref_drift"


def mass(path: Path) -> dict:
    img = cm.load_rgb(path)
    lum = 0.2126 * img[..., 0] + 0.7152 * img[..., 1] + 0.0722 * img[..., 2]
    s = float(lum.sum())
    ys, xs = np.mgrid[0:lum.shape[0], 0:lum.shape[1]]
    cx = float((lum * xs).sum() / s) if s > 0 else float("nan")
    cy = float((lum * ys).sum() / s) if s > 0 else float("nan")
    return {"sum": s, "cx": cx, "cy": cy, "max": float(lum.max())}


def main() -> int:
    markers = [int(a) for a in (sys.argv[1] if len(sys.argv) > 1
                               else "3,10,30,60,120").split(",")]
    refroot = OUT / "refroot"
    first = {}
    last = {}
    for f in markers:
        ref_bmp, muted, _ = cm.run_ref(MILK, f, SIZE, OUT / f"ref_f{f}", refroot,
                                       "klassisch", True, 180)
        lumi_png = cm.run_lumi(MILK, f, SIZE, OUT / f"lumi_f{f}", "klassisch", True, 180)
        sides = {"REF ": mass(ref_bmp), "LUMI": mass(lumi_png)}
        cm.montage(cm.load_rgb(ref_bmp), cm.load_rgb(lumi_png),
                   OUT / f"montage_f{f:03d}.png")
        for name, m in sides.items():
            first.setdefault(name, m)
            last[name] = m
            print(f"f{f:4d} {name} sum={m['sum']:8.1f} max={m['max']:.3f} "
                  f"c=({m['cx']:7.2f},{m['cy']:7.2f})"
                  f"{'  REF-STUMM' if muted and name == 'REF ' else ''}", flush=True)
    for name in first:
        a, b = first[name], last[name]
        way = float(np.hypot(b["cx"] - a["cx"], b["cy"] - a["cy"]))
        loss = 1.0 - b["sum"] / a["sum"] if a["sum"] > 0 else float("nan")
        verdict = "STEHT" if way <= 1.0 and loss <= 0.05 else "DRIFTET"
        print(f"{name}: drift {way:.2f} px, energy loss {loss * 100:.1f} % "
              f"-> {verdict}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
