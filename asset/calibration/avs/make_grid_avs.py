# -*- coding: utf-8 -*-
"""Creates a calibration GRID as a real .avs (S74, instruction from Patrik).

Usage:
  python make_grid_avs.py raster.avs [--gitter 32]

Why this is needed
------------------
Transform nodes (Movement, Dynamic Movement, Blur, Fadeout, Mosaic, …) cannot
be measured on their OWN: alone on the black starting surface both
renderers deliver black, and the comparison reports 0.000 — "no difference"
there only means "nothing to see". In the single-node run of S74 this affected
the majority of all nodes.

A transform needs a source. This one is deliberately NOT a debug overlay
of the host but a normal SuperScope in the preset — only then does the
reference (`AvsRef`) draw exactly the same grid, and only then is the
comparison valid.

What the grid can do
--------------------
A point grid whose COLOR reveals the origin: red = column share,
green = row share, blue fixed. A shifted point thus says not only
"there is something here" but also "I come from there" — shift, rotation
and mirroring can be read directly from the color gradient, without a difference image.

Deliberately only basic arithmetic and `%` in the script: the grid is the measuring
instrument, not the object of measurement. The less of the language it needs, the
less can go wrong with it. Whether it is any good is MEASURED nevertheless — the
grid alone must yield ~0 against the reference, otherwise it is useless as a basis.

Format (r_sscope.cpp load_config): entry `[id=36][len][blob]`,
blob = 0x01 + 4 length strings (point, frame, beat, init) + which_ch
+ num_colors + colors + drawmode. File = signature + root mode byte + entries.
"""
import argparse
import struct
from pathlib import Path

SIG = b"Nullsoft AVS Preset 0.2\x1a"
SSCOPE_ID = 36


def avs_string(text: str) -> bytes:
    """Length-prefixed, NUL-terminated string like Reader::loadString."""
    raw = text.encode("ascii") + b"\x00"
    return struct.pack("<i", len(raw)) + raw


def superscope_entry(point: str, frame: str, beat: str, init: str,
                     which_ch: int = 1, drawmode: int = 1) -> bytes:
    """One SuperScope entry.

    drawmode bit 0 SET = lines, cleared = points (verified on the running
    pair, S74 — the comments in the translator suggest the opposite).
    Lines are the better choice for a transform test bench anyway: a bent
    line shows the distortion as a shape, a shifted point only as a
    place.
    """
    blob = (b"\x01"
            + avs_string(point) + avs_string(frame)
            + avs_string(beat) + avs_string(init)
            + struct.pack("<i", which_ch)
            + struct.pack("<i", 1) + struct.pack("<i", 0x00FFFFFF)
            + struct.pack("<i", drawmode))
    return struct.pack("<i", SSCOPE_ID) + struct.pack("<i", len(blob)) + blob


def gradient_code(rows: int):
    """Full-area color gradient: one horizontal line per row from border to border.

    Reveals what a point grid cannot: color errors, gamma, saturation,
    blend modes — everything that needs an AREA. Two points per row, so
    economical (240 rows = 480 points).
    """
    init = f"n={rows * 2};z={rows}"
    frame = "k=-1"
    point = ("k=k+1;"
             "zi=(k-k%2)/2;"
             "x=(k%2)*2-1;"
             "y=zi/(z-1)*2-1;"
             "red=zi/(z-1);"
             "green=1-zi/(z-1);"
             "blue=0.5")
    return point, frame, "", init


def wedge_code(levels: int):
    """Gray wedge in `steps` steps — for gamma, clipping and brightness scales.

    Deliberately without color: a brightness error can be read in grayscale, in
    chromatic values it mixes with color errors.
    """
    init = f"n={levels * 2};z={levels}"
    frame = "k=-1"
    point = ("k=k+1;"
             "zi=(k-k%2)/2;"
             "x=(k%2)*2-1;"
             "y=zi/(z-1)*2-1;"
             "red=zi/(z-1);"
             "green=zi/(z-1);"
             "blue=zi/(z-1)")
    return point, frame, "", init


def cross_code():
    """Crosshair + frame — origin, axis direction and aspect ratio.

    Answers the questions on which I got stuck in S74: is the
    origin in the center, does y point up or down, and is the image
    rectified? Ten points, one polyline.
    """
    init = "n=10"
    frame = ""
    point = ("k=if(equal(i,0),0,k+1);"
             "x=if(below(k,1),-1,if(below(k,2),1,if(below(k,3),1,"
             "if(below(k,4),-1,if(below(k,5),-1,if(below(k,6),1,"
             "if(below(k,7),0,if(below(k,8),0,if(below(k,9),0,0)))))))));"
             "y=if(below(k,1),-1,if(below(k,2),-1,if(below(k,3),1,"
             "if(below(k,4),1,if(below(k,5),-1,if(below(k,6),1,"
             "if(below(k,7),1,if(below(k,8),-1,if(below(k,9),0,0)))))))));"
             "red=1;green=1;blue=1")
    return point, frame, "", init


def grid_code(gitter: int):
    """Point grid gitter x gitter, the color encodes the origin.

    `k` counts through the points of the frame (set to -1 in the frame code).
    Column/row without floor(): cx = k%g, cy = (k-cx)/g — both exact in
    integers, so that no rounding question gets in the way.
    """
    init = f"n={gitter * gitter};g={gitter}"
    frame = "k=-1"
    point = ("k=k+1;"
             "cx=k%g;"
             "cy=(k-cx)/g;"
             "x=cx/(g-1)*2-1;"
             "y=cy/(g-1)*2-1;"
             "red=cx/(g-1);"
             "green=cy/(g-1);"
             "blue=0.5")
    return point, frame, "", init


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("ziel", type=Path)
    ap.add_argument("--muster", default="gitter",
                    choices=["gitter", "verlauf", "keil", "kreuz"],
                    help="gitter = dot grid with color of origin (shift, "
                         "distortion) · verlauf = full-area color gradient "
                         "(color, gamma, blend) · keil = gray wedge (brightness, "
                         "clipping) · kreuz = crosshair + frame (origin, "
                         "axis direction, aspect ratio)")
    ap.add_argument("--gitter", type=int, default=32,
                    help="points per axis or lines/steps (default 32)")
    ap.add_argument("--punkte", action="store_true",
                    help="points instead of lines (drawmode 0) — if the "
                         "line connectors at the end of a row get in the way")
    args = ap.parse_args()

    if args.gitter < 2:
        print("ERROR: --gitter needs at least 2")
        return 2

    if args.muster == "gitter":
        point, frame, beat, init = grid_code(args.gitter)
        punkte = args.gitter * args.gitter
    elif args.muster == "verlauf":
        point, frame, beat, init = gradient_code(args.gitter)
        punkte = args.gitter * 2
    elif args.muster == "keil":
        point, frame, beat, init = wedge_code(args.gitter)
        punkte = args.gitter * 2
    else:
        point, frame, beat, init = cross_code()
        punkte = 10

    # A measuring instrument must not run into a known error: LumiViz
    # clamps the point count at 4096, the original only at 128*1024 (finding
    # S74). Above that, one measures the cutoff instead of the effect.
    if punkte > 4096:
        print(f"WARNING: {punkte} points — LumiViz clamps at 4096, the "
              f"original only at 131072. The measuring tool then also measures "
              f"its own cutoff (S74 finding).")
    entry = superscope_entry(point, frame, beat, init,
                             drawmode=0 if args.punkte else 1)
    args.ziel.parent.mkdir(parents=True, exist_ok=True)
    args.ziel.write_bytes(SIG + b"\x00" + entry)
    print(f"{args.ziel.name}: pattern '{args.muster}', {punkte} points, "
          f"{'points' if args.punkte else 'lines'}")
    print("CHECK before measuring with it: the grid ALONE must give ~0 "
          "against AvsRef.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
