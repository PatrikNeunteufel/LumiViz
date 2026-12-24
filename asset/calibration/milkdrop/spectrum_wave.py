# -*- coding: utf-8 -*-
"""Spectrum wave probe (S80): do custom waves with bSpectrum=1 return the same
value1/value2 as the original?

Cause: `martin - stratospheric turbulences` builds its particle positions from
an INVISIBLE spectrum wave (per_point: gmegabuf(t1) = … value1+value2).
If the values are wrong, all glowing spheres land somewhere else.

The probe draws a spectrum wave VISIBLY as a curve: x = sample,
y = 0.1 + k·(value1+value2). Measured is the height of the curve per image column
(centroid of the bright pixels) — a profile that can be compared directly.
Second probe with bSpectrum=0 (waveform) as a cross-check.

Usage:  python spectrum_wave.py [--frames N]
"""
import argparse
import shutil
import sys
from pathlib import Path

import numpy as np
from PIL import Image

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE))
import compare_milkref as cm  # noqa: E402

OUT = cm.REPO / "out/milkref_spektrum"

HEADER = """MILKDROP_PRESET_VERSION=201
PSVERSION=0
PSVERSION_WARP=0
PSVERSION_COMP=0
[preset00]
fDecay=0.000
fGammaAdj=1.000
fVideoEchoAlpha=0.000
nWaveMode=0
fWaveAlpha=0.000
bModWaveAlphaByVolume=0
zoom=1.00000
rot=0.00000
warp=0.00000
ob_a=0.000
ib_a=0.000
mv_a=0.000
wavecode_0_enabled=1
wavecode_0_samples={samples}
wavecode_0_sep=0
wavecode_0_bSpectrum={spektrum}
wavecode_0_bUseDots=1
wavecode_0_bDrawThick=1
wavecode_0_bAdditive=0
wavecode_0_scaling={scaling}
wavecode_0_smoothing={smoothing}
wavecode_0_r=1.000
wavecode_0_g=1.000
wavecode_0_b=1.000
wavecode_0_a=1.000
wave_0_per_point1=x = sample;
wave_0_per_point2=y = 0.1 + {k}*(value1+value2);
"""


def preset(name: str, **p) -> Path:
    target_path = OUT / "presets" / f"{name}.milk"
    target_path.parent.mkdir(parents=True, exist_ok=True)
    target_path.write_text(HEADER.format(**p), encoding="latin-1")
    return target_path


def ref(milk: Path, frames: int, size: str) -> np.ndarray:
    root = cm.build_ref_root(OUT / "refroot")
    shutil.copy2(milk, root / milk.name)
    out = OUT / "ref"
    out.mkdir(parents=True, exist_ok=True)
    cm.start_ref([str(root / milk.name), "--frames", str(frames), "--size",
                    size, "--out", str(out), "--zufall-lumiviz", "--mesh", "32x24"],
                   capture_output=True)
    return cm.load_rgb(out / f"{milk.stem}_ref.bmp")


def lumi(milk: Path, frames: int, size: str) -> np.ndarray:
    return cm.load_rgb(cm.run_lumi(milk, frames, size, OUT / "lumi", "klassisch", False, 300))


def profile(img: np.ndarray) -> np.ndarray:
    """Height of the curve per image column, 0 = bottom, 1 = top (NaN = nothing)."""
    lum = img.mean(axis=2)
    h = lum.shape[0]
    ys = np.arange(h)[:, None]
    weight = (lum > 0.5).astype(float)
    s = weight.sum(axis=0)
    with np.errstate(invalid="ignore", divide="ignore"):
        y = (weight * ys).sum(axis=0) / s
    return 1.0 - y / (h - 1)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--frames", type=int, default=60)
    ap.add_argument("--size", default="640x480")
    a = ap.parse_args()
    probes = [
        ("spektrum", dict(samples=128, spektrum=1, scaling="3.54480", smoothing="0.13000", k=0.4)),
        ("wellenform", dict(samples=128, spektrum=0, scaling="1.00000", smoothing="0.00000", k=0.2)),
    ]
    for name, p in probes:
        milk = preset(f"Spektrum_{name}", **p)
        r, l = ref(milk, a.frames, a.size), lumi(milk, a.frames, a.size)
        pr, pl = profile(r), profile(l)
        valid = ~np.isnan(pr) & ~np.isnan(pl)
        print(f"{name:10s}: columns with a curve: original {int((~np.isnan(pr)).sum())}, "
              f"LumiViz {int((~np.isnan(pl)).sum())}; mean height original "
              f"{np.nanmean(pr):.3f}, LumiViz {np.nanmean(pl):.3f}; "
              f"height deviation {np.abs(pr[valid] - pl[valid]).mean() if valid.any() else float('nan'):.3f}",
              flush=True)
        bow = np.concatenate([r, np.ones((r.shape[0], 4, 3)) * 0.5, l], axis=1)
        Image.fromarray((bow * 255).astype(np.uint8)).save(OUT / f"{name}.png")
        # Profile in eighths for an overview
        parts = np.array_split(np.arange(len(pr)), 8)
        print("   Eighths original: " + " ".join(f"{np.nanmean(pr[t]):.2f}" for t in parts))
        print("   Eighths LumiViz : " + " ".join(f"{np.nanmean(pl[t]):.2f}" for t in parts))
    return 0


if __name__ == "__main__":
    sys.exit(main())
