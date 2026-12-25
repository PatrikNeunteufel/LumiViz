# -*- coding: utf-8 -*-
"""Lattice probe (S80): in which order do the lattice points compute their
per_pixel code — in the original and in ours?

Cause: presets that roll the dice PER LATTICE POINT (`Rock The House`:
`zoom=1+0.1*sin(…)*(rand(3)-1)`) match worse with the original rand(),
although the generator is demonstrably exact (`test_NseelRandom`). Suspicion:
the points draw in a different order, each one gets the number of another.

Setup per probe (`Gitter_K<k>.milk`, created by this script):
- a large shape paints a radial gradient in frames 1-3, after that
  the image stands still (decay=1, zoom=1, warp=0, no shader);
- `per_pixel` counts the points (`idx` 0..824 per frame at 32x24);
- ONLY point `idx == K` gets a push `dx` — the image is distorted there.

Measured is the centroid of the difference to the control (without push) — the
position of point K on the screen. Both sides: reference with `--mesh 32x24`.

Usage:  python lattice_probe.py            -> table reference | LumiViz per K
"""
import shutil
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).parent
sys.path.insert(0, str(HERE.parent))
import compare_milkref as cm  # noqa: E402

OUT = cm.REPO / "out/milkref_gitter"
SIZE = "320x240"
FRAMES = int(__import__("os").environ.get("GITTER_FRAMES", "30"))
KS = [-1, 0, 1, 34, 35, 67, 100, 250, 412, 413, 445, 600, 790, 824]  # -1 = control
COLUMNS = 33  # 32x24 mesh = 33x25 points

TEMPLATE = """MILKDROP_PRESET_VERSION=201
PSVERSION=0
PSVERSION_WARP=0
PSVERSION_COMP=0
[preset00]
fRating=3.000
fGammaAdj=1.000
fDecay=1.000
fVideoEchoZoom=1.000
fVideoEchoAlpha=0.000
nVideoEchoOrientation=0
nWaveMode=0
bAdditiveWaves=0
bWaveDots=0
bWaveThick=0
bModWaveAlphaByVolume=0
bMaximizeWaveColor=0
bTexWrap=0
bDarkenCenter=0
bRedBlueStereo=0
bBrighten=0
bDarken=0
bSolarize=0
bInvert=0
fWaveAlpha=0.000
fWaveScale=1.000
fWaveSmoothing=0.000
fWaveParam=0.000
fModWaveAlphaStart=0.750
fModWaveAlphaEnd=0.950
fWarpAnimSpeed=1.000
fWarpScale=1.000
fZoomExponent=1.00000
fShader=0.000
zoom=1.00000
rot=0.00000
cx=0.500
cy=0.500
dx=0.00000
dy=0.00000
warp=0.00000
sx=1.00000
sy=1.00000
wave_r=1.000
wave_g=1.000
wave_b=1.000
wave_x=0.500
wave_y=0.500
ob_size=0.010
ob_r=0.000
ob_g=0.000
ob_b=0.000
ob_a=0.000
ib_size=0.010
ib_r=0.000
ib_g=0.000
ib_b=0.000
ib_a=0.000
nMotionVectorsX=12.000
nMotionVectorsY=9.000
mv_dx=0.000
mv_dy=0.000
mv_l=0.900
mv_r=1.000
mv_g=1.000
mv_b=1.000
mv_a=0.000
shapecode_0_enabled=1
shapecode_0_sides=40
shapecode_0_additive=0
shapecode_0_thickOutline=0
shapecode_0_textured=0
shapecode_0_num_inst=1
shapecode_0_x=0.500
shapecode_0_y=0.500
shapecode_0_rad=3.000
shapecode_0_ang=0.000
shapecode_0_tex_ang=0.000
shapecode_0_tex_zoom=1.000
shapecode_0_r=0.000
shapecode_0_g=0.000
shapecode_0_b=0.000
shapecode_0_a=1.000
shapecode_0_r2=1.000
shapecode_0_g2=1.000
shapecode_0_b2=1.000
shapecode_0_a2=1.000
shapecode_0_border_r=1.000
shapecode_0_border_g=1.000
shapecode_0_border_b=1.000
shapecode_0_border_a=0.000
shape_0_per_frame1=a=below(q1,3.5);
shape_0_per_frame2=a2=a;
per_frame_1=cnt=cnt+1;
per_frame_2=q1=cnt;
per_pixel_1=idx=k; k=k+1; k=k*below(k,{punkte});
per_pixel_2=dx=dx+0.02*equal(idx,{K})*above(q1,3.5);
"""


def create(k: int) -> Path:
    target_path = OUT / "presets" / f"Gitter_K{k if k >= 0 else 'X'}.milk"
    target_path.parent.mkdir(parents=True, exist_ok=True)
    target_path.write_text(TEMPLATE.format(K=k, points=COLUMNS * 25), encoding="latin-1")
    return target_path


def ref(milk: Path) -> np.ndarray:
    root = cm.build_ref_root(OUT / "refroot")
    duplicate = root / milk.name
    shutil.copy2(milk, duplicate)
    out = OUT / "ref"
    out.mkdir(parents=True, exist_ok=True)
    cm.start_ref([str(duplicate), "--frames", str(FRAMES), "--size", SIZE,
                    "--out", str(out), "--random-lumiviz", "--mesh", "32x24"],
                   capture_output=True)
    return cm.load_rgb(out / f"{milk.stem}_ref.bmp")


def lumi(milk: Path) -> np.ndarray:
    return cm.load_rgb(cm.run_lumi(milk, FRAMES, SIZE, OUT / "lumi", "classic", True, 300))


def placement(image: np.ndarray, control: np.ndarray) -> str:
    d = np.abs(image - control).sum(axis=2)
    s = d.sum()
    if s < 1e-6:
        return "   (keine Wirkung)   "
    ys, xs = np.mgrid[0:d.shape[0], 0:d.shape[1]]
    return f"x={float((d * xs).sum() / s):6.1f} y={float((d * ys).sum() / s):6.1f}"


def effect(image: np.ndarray, control: np.ndarray) -> np.ndarray:
    """What the push changes in the image (luma, signed)."""
    lum = lambda x: 0.2126 * x[..., 0] + 0.7152 * x[..., 1] + 0.0722 * x[..., 2]  # noqa: E731
    return lum(image) - lum(control)


def equality(a: np.ndarray, b: np.ndarray) -> float:
    """Correlation of two effect images: 1 = identical effect, 0 = independent.
    Robust against the small difference of the control images (shape offset by
    1 px, Offene_Punkte §3) — the change is compared, not the image."""
    a = a.ravel() - a.mean()
    b = b.ravel() - b.mean()
    n = float(np.sqrt((a * a).sum() * (b * b).sum()))
    return float((a * b).sum() / n) if n > 0 else float("nan")


def random_probe() -> None:
    """Part 2: randomness PER LATTICE POINT. Every point pushes by 0.004*(rand(3)-1).
    If generator, stream and order are right, the pattern acts as in the original
    — with the previous rand() (whole numbers) it does not."""
    import os
    text = TEMPLATE.format(K=-1, points=COLUMNS * 25).replace(
        "per_pixel_2=dx=dx+0.02*equal(idx,-1)*above(q1,3.5);",
        "per_pixel_2=dx=dx+0.004*(rand(3)-1)*above(q1,3.5);\n"
        "per_pixel_3=dy=dy+0.004*(rand(3)-1)*above(q1,3.5);")
    milk = OUT / "presets" / "Gitter_Zufall.milk"
    milk.write_text(text, encoding="latin-1")
    control = create(-1)
    wr = effect(ref(milk), ref(control))
    lk = lumi(control)
    os.environ.pop("LUMIVIZ_MILKDROP_EEL_RAND", None)
    wb = effect(lumi(milk), lk)
    os.environ["LUMIVIZ_MILKDROP_EEL_RAND"] = "original"
    where = effect(lumi(milk), lk)
    os.environ.pop("LUMIVIZ_MILKDROP_EEL_RAND", None)
    print(f"Randomness per grid point ({FRAMES} frames) — match of the effect with the "
          f"original: LumiViz so far {equality(wr, wb):+.3f} · original rand "
          f"{equality(wr, where):+.3f}")


def pattern_probe() -> None:
    """Part 3: the same push pattern WITHOUT randomness ((idx%3)-1) — checks whether the
    offset per lattice point has the same effect on both sides."""
    text = TEMPLATE.format(K=-1, points=COLUMNS * 25).replace(
        "per_pixel_2=dx=dx+0.02*equal(idx,-1)*above(q1,3.5);",
        "per_pixel_2=dx=dx+0.004*((idx%3)-1)*above(q1,3.5);\n"
        "per_pixel_3=dy=dy+0.004*((idx%5)-2)*above(q1,3.5);")
    milk = OUT / "presets" / "Gitter_Muster.milk"
    milk.write_text(text, encoding="latin-1")
    control = create(-1)
    wr = effect(ref(milk), ref(control))
    wl = effect(lumi(milk), lumi(control))
    print(f"Pattern per grid point, without randomness ({FRAMES} frames) — match of the "
          f"effect with the original: {equality(wr, wl):+.3f}")


def main() -> int:
    if "zufall" in sys.argv[1:]:
        random_probe()
        return 0
    if "muster" in sys.argv[1:]:
        pattern_probe()
        return 0
    presets = {k: create(k) for k in KS}
    r0, l0 = ref(presets[-1]), lumi(presets[-1])
    print(f"Check: reference luma {r0.mean():.3f}, LumiViz-Luma {l0.mean():.3f}")
    print(f"{'K':>5} {'expected (row, column)':>26} | {'Reference':^22} | {'LumiViz':^22}")
    for k in KS[1:]:
        print(f"{k:5d} {'(' + str(k // COLUMNS) + ', ' + str(k % COLUMNS) + ')':>26} | "
              f"{placement(ref(presets[k]), r0):22s} | {placement(lumi(presets[k]), l0):22s}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
