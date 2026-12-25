"""Probe presets for the Color Map APE (S49).

The Color Map effect is an APE (colormap.ape) — we have no source code,
so its characteristic curve is MEASURED: a color gradient (a different
RGB combination per image column) is rendered once without and once with Color Map.
The complete mapping falls out of the pairs (input color, output color) —
key function, color stop interpolation, behavior beyond the last
color stop, blend mode.

  python make_colormap_probes.py        # creates colormap_probe/*.avs

The reference run needs AvsRef WITH real APEs:
  AvsRef colormap_probe/<x>.avs --frames 2 --size 256x256 --ape-dir <collection>
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
from avs_preset_lib import clear_screen, i32, preset, superscope  # noqa: E402

OUT = Path(__file__).parent / "colormap_probe"
# The measuring sweep (single-color images per input value) is throwaway material
# and ends up under out/ — only the 18 structured probes stay in the repo.
SWEEP = (Path(__file__).parent / "../../../out/colormap_probe_solid").resolve()
APE_ID = 16384  # kApeIdBase — AvsParser accepts any id >= 16384


def ape(name: str, blob: bytes) -> bytes:
    """APE entry: [id>=16384][32-byte name][len][blob]."""
    raw = name.encode("ascii")[:32]
    return i32(APE_ID) + raw + b"\x00" * (32 - len(raw)) + i32(len(blob)) + blob


def color_map(stops, key: int = 0, blend: int = 0, adjust: int = 128) -> bytes:
    """Color Map blob according to decodeColorMap (AvsParserEffects.hpp:709)."""
    blob = i32(key) + i32(blend) + i32(0)          # key, blendMode, mapCycleMode
    blob += bytes([adjust & 0xFF, 0, 0, 0])        # adjustBlend, null, dsfb, speed
    for m in range(8):                             # 8 fixed map headers
        n = len(stops) if m == 0 else 0
        blob += i32(1 if m == 0 else 0) + i32(n) + i32(m) + b"\x00" * 48
    for pos, col in stops:                         # only map 0 has entries
        blob += i32(pos) + i32(col) + i32(0)
    return ape("Color Map", blob)


# Color cloud 128x128: R runs across the columns, G in the opposite direction, B across the
# rows — all three channels vary independently, so that the key variants
# (R / G / B / (R+G+B)/2 / MAX / (R+G+B)/3) can be clearly told apart.
# Point cloud instead of a polyline: lines interpolate colors between the
# vertices, and the drawing paths of both renderers would have to be
# congruent for that — points are independent of each other. The curve
# is derived PER RENDERER from the pair (ramp, ramp+map) anyway.
# 256 columns x 64 rows: R covers 0..255 WITHOUT GAPS (otherwise curve
# support values remain unmeasured), G in the opposite direction, B across the rows.
RAMP_INIT = "n=16384"
RAMP_POINT = (
    "k=i*(n-1);gy=floor(k/256);gx=k-256*gy;"
    "x=-1+2*gx/255;y=-1+2*gy/63;"
    "red=gx/255;green=1-gx/255;blue=gy/63"
)


def ramp() -> bytes:
    return superscope(RAMP_POINT, init=RAMP_INIT, drawmode=0)  # Points


def main() -> None:
    OUT.mkdir(exist_ok=True)
    # Identity gradient black->white: the result IS the key function.
    ident = [(0, 0x000000), (255, 0xFFFFFF)]
    files = {}
    for key in range(6):
        files[f"01_key{key}_ident"] = preset(ramp(), color_map(ident, key=key),
                                             clear_every_frame=True)
    # Reference without Color Map (supplies the input colors per pixel)
    files["00_rampe"] = preset(ramp(), clear_every_frame=True)
    # Color stop interpolation + behavior beyond the last stop
    # key=0: the index is R and covers 0..255 -> the whole curve incl.
    # the range BEYOND the last color stop (140) becomes visible.
    files["02_stops_bis140"] = preset(
        ramp(),
        color_map([(0, 0x000000), (65, 0xFF8040), (92, 0xFFFF80), (140, 0x000000)],
                  key=0),
        clear_every_frame=True)
    # Single spans black->white: the interpolation law of the APE falls
    # directly out of obs(v) (span width varies, key 0 -> index = R).
    for span in (16, 64, 128, 200, 254, 255):
        files[f"04_span{span:03d}"] = preset(
            ramp(), color_map([(0, 0x000000), (span, 0xFFFFFF)], key=0),
            clear_every_frame=True)
    # Three color stops: shows whether only the LAST span is divided differently.
    files["05_drei_stops"] = preset(
        ramp(), color_map([(0, 0x000000), (64, 0xFFFFFF), (255, 0x000000)], key=0),
        clear_every_frame=True)
    # Blend modes on the same gradient (0 replace, 1 additive, 4 50/50)
    for blend in (0, 1, 4):
        files[f"03_blend{blend}"] = preset(ramp(), color_map(ident, key=0, blend=blend),
                                           clear_every_frame=True)
    # Sweep: SINGLE-COLOR images. The input value is thus known exactly (the
    # point cloud above scatters through rasterization) — this is the probe on
    # which the curve and blend modes really depend.
    SWEEP.mkdir(parents=True, exist_ok=True)
    for f in SWEEP.glob("*.avs"):
        f.unlink()
    vals = sorted(set(list(range(0, 256, 8)) + [1, 2, 3, 63, 65, 127, 129, 199,
                                                201, 253, 254, 255]))
    sweep = 0
    for span in (16, 64, 200, 254, 255):
        for v in vals:
            (SWEEP / f"s{span:03d}_v{v:03d}.avs").write_bytes(preset(
                clear_screen(color=(v << 16) | (v << 8) | v),
                color_map([(0, 0x000000), (span, 0xFFFFFF)], key=0),
                clear_every_frame=True))
            sweep += 1
    for blend in range(10):
        for v in (0, 32, 64, 96, 128, 160, 192, 224, 255):
            (SWEEP / f"b{blend}_v{v:03d}.avs").write_bytes(preset(
                clear_screen(color=(v << 16) | (v << 8) | v),
                color_map([(0, 0x000000), (64, 0xFFFFFF)], key=0, blend=blend,
                          adjust=128),
                clear_every_frame=True))
            sweep += 1
    print(f"{sweep} sweep probes -> {SWEEP}")

    for name, data in files.items():
        (OUT / f"{name}.avs").write_bytes(data)
        print(f"  {name}.avs  ({len(data)} Bytes)")
    print(f"{len(files)} probes -> {OUT}")


if __name__ == "__main__":
    main()
