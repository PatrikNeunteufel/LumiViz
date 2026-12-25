# -*- coding: utf-8 -*-
"""Test bench: does EVERY ns-eel2 function return the same value in LumiViz as in MilkDrop? (S74)

Usage:
  python make_eelprobe_milk.py <target folder>

Then ONE process per probe on both sides (otherwise presets inherit the image of
their predecessor — calibration plan §0.1):

  MilkdropStandalone <probe.milk> --auto --frames 30 --size 320x240 --out <lumi>
  MilkdropRef        <probe.milk> --frames 30 --size 320x240 --out <ref>

Counterpart of `asset/calibration/avs/make_eelprobe_avs.py` for the AVS branch.

Why it is built differently from the AVS one
--------------------------------------------
In AVS a SuperScope carries the value into the image over 320 sampling points. MilkDrop
has no counterpart to that: the per-pixel code controls the distortion, not the
color. What remains here are the **border colors** (`ob_*` outer, `ib_*` inner) —
two solid areas whose color is set by the per-frame code.

It follows: **three sampling points per file** (the three channels of the outer
border), 8 bits per channel. TWO files are therefore created per function
(`_a` and `_b`) — six points together. Coarse enough to find a wrong
function value; too coarse to settle rounding questions. For the latter
there is the AVS branch — the functions are the same library calls.

**Only the OUTER border is used** (`ob_size = 0.5`, fills the area).
The inner one was the first attempt and failed as a means of measurement: the
reference fills the area with a constant red (0.78/0/0) that stays the same
for different presets and thus is not a computed value
(measured S74). The outer border, by contrast, is exact to 8-bit rounding —
rule 1: measure only with the part that passed acceptance.

Built time-independent (fixed arguments, no `time`): `MilkdropRef` measures the
WALL CLOCK, a time-dependent value would never be comparable between the sides
(§9 of the MilkDrop notes).

Gamma, brighten/darken, solarize, invert, echo and
waves are set to neutral — the border is to come through unaltered.
"""
import argparse
from pathlib import Path

# Per entry: (expression with `a` as argument, normalization to 0..1, remark)
# Six arguments a1..a6 sample the domain.
PROBES = {
    "sin":     ("sin(a)",        "(r+1)/2",             ""),
    "cos":     ("cos(a)",        "(r+1)/2",             ""),
    "tan":     ("tan(a*0.4)",    "(r+2)/4",             "Pole gemieden"),
    "asin":    ("asin(a*0.3)",   "(r+1.5708)/3.14159",  ""),
    "acos":    ("acos(a*0.3)",   "r/3.14159",           ""),
    "atan":    ("atan(a)",       "(r+1.5708)/3.14159",  ""),
    "atan2":   ("atan2(a,0.5)",  "(r+3.14159)/6.28318", ""),
    "sqr":     ("sqr(a*0.5)",    "r/4",                 ""),
    "sqrt":    ("sqrt(abs(a))",  "r/2",                 ""),
    "pow":     ("pow(abs(a),3)", "r/8",                 ""),
    "exp":     ("exp(a*0.5)",    "r/8",                 ""),
    "log":     ("log(abs(a)+0.1)", "(r+2.303)/4.606",   ""),
    "log10":   ("log10(abs(a)+0.1)", "(r+1)/2",         ""),
    "abs":     ("abs(a)",        "r/3",                 ""),
    "min":     ("min(a,0.5)",    "(r+3)/6",             ""),
    "max":     ("max(a,0.5)",    "(r+3)/6",             ""),
    "sigmoid": ("sigmoid(a,1)",  "(r+1)/2",             ""),
    "sign":    ("sign(a)",       "(r+1)/2",             ""),
    "band":    ("band(a,1)",     "r",                   ""),
    "bor":     ("bor(a,0)",      "r",                   ""),
    "floor":   ("floor(a)",      "(r+3)/6",             ""),
    "ceil":    ("ceil(a)",       "(r+3)/6",             ""),
    "invsqrt": ("invsqrt(abs(a)+0.25)", "r/2",
                "NAEHERUNG — kleine Abweichung erwartet"),
    "exec2":   ("exec2(a,a*0.5)", "(r+1.5)/3",          ""),
    "exec3":   ("exec3(a,a*2,a*0.5)", "(r+1.5)/3",      ""),
    "rand":    ("rand(2)*0",     "r",
                "ZUFALL — auf 0 gezwungen; geprueft wird nur, dass beide laufen"),
    "megabuf": ("megabuf(8)",    "r",
                "Speicher: vorher beschrieben, s. Vorbereitung"),
    "gmegabuf": ("gmegabuf(8)",  "r",
                 "globaler Speicher"),
    # specific to ns-eel2, not present in AVS EEL
    "while":   ("q1",            "r/8",
                "NUR ns-eel2 — Schleife bis Bedingung 0"),
    "memset":  ("megabuf(20)",   "r",  "NUR ns-eel2"),
    "memcpy":  ("megabuf(28)",   "r",  "NUR ns-eel2 — liest, was memcpy kopiert hat"),
    "freembuf": ("megabuf(8)",   "r",
                 "NUR ns-eel2 — nach freembuf(0) muss der Wert noch stehen"),
}

# Six sampling points, deliberately asymmetric (sign errors should stand out),
# split over two files of three channels each
ARGUMENTS_A = [-2.5, -0.75, -0.1]
ARGUMENTS_B = [0.3, 1.4, 2.8]

HEADER = """MILKDROP_PRESET_VERSION=201
PSVERSION=2
PSVERSION_WARP=2
PSVERSION_COMP=2
[preset00]
fRating=5.000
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
fModWaveAlphaStart=0.710
fModWaveAlphaEnd=1.300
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
wave_r=0.000
wave_g=0.000
wave_b=0.000
wave_x=0.500
wave_y=0.500
ob_size=0.500
ob_a=1.000
ib_size=0.000
ib_a=0.000
ib_r=0.000
ib_g=0.000
ib_b=0.000
nMotionVectorsX=0.000
nMotionVectorsY=0.000
mv_dx=0.000
mv_dy=0.000
mv_l=0.000
mv_r=0.000
mv_g=0.000
mv_b=0.000
mv_a=0.000
"""


def probe_text(expression: str, norm: str, arguments) -> str:
    """Per-frame code that evaluates the function at three points.

    The three values end up in the channels of the outer border, which fills the
    whole area. Clamped to 0..1 so that an outlier does not vanish as
    black/white but stays visible at the limit.
    """
    rows = []
    n = 1

    def add(code: str):
        nonlocal n
        rows.append(f"per_frame_{n}={code}")
        n += 1

    # Prepare memory so that megabuf/gmegabuf/memset/memcpy find something there
    add("megabuf(8) = 0.375;")
    add("gmegabuf(8) = 0.625;")
    add("megabuf(9) = 0.375;")
    add("memset(20, 0.5, 4);")
    add("memcpy(28, 8, 4);")
    # NO re-setting of megabuf(28)! In the first attempt
    # `megabuf(31) = megabuf(8)` stood here — the memcpy probe then read a value
    # it had placed there itself and wrongly reported OK (S74).
    # while counter (ns-eel2 only)
    add("freembuf(0);")
    add("q1 = 0;")
    add("while( exec2( q1 = q1 + 1, below(q1, 5) ) );")

    targets = ["ob_r", "ob_g", "ob_b"]
    for target, a in zip(targets, arguments):
        add(f"a = {a};")
        add(f"r = {expression};")
        add(f"v = {norm};")
        add("v = if(below(v,0), 0, if(above(v,1), 1, v));")
        add(f"{target} = v;")
    return "\n".join(rows) + "\n"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("target", type=Path)
    args = ap.parse_args()
    args.target.mkdir(parents=True, exist_ok=True)

    count = 0
    for name, (expression, norm, remark) in sorted(PROBES.items()):
        for suffix, arguments in (("a", ARGUMENTS_A), ("b", ARGUMENTS_B)):
            text = HEADER + probe_text(expression, norm, arguments)
            (args.target / f"eel_{name}_{suffix}.milk").write_text(text, encoding="ascii")
            count += 1
        if remark:
            print(f"  eel_{name:<10} {remark}")
    print(f"{count} function probes ({len(PROBES)} functions x 2) -> {args.target}")
    print("IMPORTANT: one process per preset — otherwise MilkDrop presets inherit the "
          "image of the previous one (calibration plan §0.1).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
