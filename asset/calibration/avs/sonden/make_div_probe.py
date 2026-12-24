#!/usr/bin/env python3
"""EEL division probe for AvsRef (S67): builds sonde_div.avs.

Clarifies the AVS EEL division contract (counterpart to the MilkdropRef probe
asset/Milkdrop3/sonden/): a superscope draws a line whose color
encodes the result of 2/0 —
  RED   = inf   (above(abs(v), 1e6))
  GREEN = exactly 0 (equal(v, 0))
  BLUE  = NaN   (equal(z/z, z/z) is then 0)
Evaluation: mean RGB ratio of AvsRef vs. AvsStandalone.
Format according to AvsParser (readCodeQuartet: version 1 + 4 length-prefixed
strings [point, frame, beat, init], then which_ch/num_colors/colors/drawmode).
"""
from pathlib import Path
import struct

HERE = Path(__file__).parent

INIT = b"n=200;"
FRAME = b"zz=0; vv=2/zz; nanv=zz/zz;"
BEAT = b""
POINT = (b"x=i*2-1; y=0;"
         b"red=if(above(abs(vv),1000000),1,0);"
         b"green=if(equal(vv,0),1,0);"
         b"blue=if(equal(nanv,nanv),0,1);")


def s(code: bytes) -> bytes:
    """save_string format: int32 length incl. NUL + bytes + NUL."""
    return struct.pack("<i", len(code) + 1) + code + b"\x00"


def main() -> None:
    blob = b"\x01" + s(POINT) + s(FRAME) + s(BEAT) + s(INIT)
    blob += struct.pack("<i", 0)          # which_ch (source)
    blob += struct.pack("<i", 1)          # num_colors
    blob += struct.pack("<i", 0xFFFFFF)   # color (overwritten per point)
    blob += struct.pack("<i", 1)          # drawmode: lines
    entry = struct.pack("<ii", 36, len(blob)) + blob   # 36 = SuperScope

    preset = b"Nullsoft AVS Preset 0.2\x1a" + b"\x01" + entry  # Mode 1 = clear
    out = HERE / "sonde_div.avs"
    out.write_bytes(preset)
    print(f"{out} ({len(preset)} Bytes)")


if __name__ == "__main__":
    main()
