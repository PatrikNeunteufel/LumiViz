# -*- coding: utf-8 -*-
"""Test bench for the global buffers: save, restore, blend (S74).

Usage:
  python make_bufferprobe_avs.py <target folder> --raster gitter.avs --second verlauf.avs

Why a separate one
------------------
The list test bench covers `blendin = 12` (buffer as mask), but with an
**unwritten** buffer — both renderers deliver one single image each there,
the probe does not discriminate (measured S74). Without a cycle nothing has
been said about the buffer path.

A cycle needs three steps, and exactly these are built by this generator:

    grid  ->  BufferSave(save, N)  ->  second image  ->  BufferSave(restore, N, blend)

The first step stores a known content, the second changes the visible
image, the third brings back what was stored. If the result deviates from
the reference, the buffer path is to blame — grid and second image have been
accepted individually.

Format (r_stack.cpp load_config): entry `[id=18][len][dir][which][blend][adjblend_val]`
  dir   0 = framebuffer -> buffer (save) · 1 = buffer -> framebuffer
        (restore) · >=2 = alternating on every call
  which buffer number 0..7 (NBUF)
  blend 0 = replace · 1 = 50/50 · 2 = additive · 3 = every other pixel
        (checkerboard, offset per line) · 4 = subtractive · 5 = every other line

The two RASTER modes (3 and 5) count lines from the TOP. Whoever rebuilds them in
GLSL via `gl_FragCoord.y` hits exactly the opposite pixels at an even image height —
measured S74: MAE 0.451 at height 240, 0.002 at 241.

**Unwritten buffer:** the original creates the global buffers zeroed.
What a restore without a previous save delivers is thus itself a
contract — and exactly such initial states tend to diverge between
replica and original. The probe `leer_*` checks it explicitly.
"""
import argparse
import struct
from pathlib import Path

SIG = b"Nullsoft AVS Preset 0.2\x1a"
BUFSAVE_ID = 18

# Blend codes from r_stack.cpp. CAUTION with 3: this is NOT the adjustable
# blend but a checkerboard offset per line — `adjblend_val` plays no role
# there. The misnaming in the first attempt (S74) led to the wrong
# statement "the value has no effect".
BLEND_NAMES = {0: "ersetzen", 1: "50_50", 2: "additiv", 3: "jeder_2_pixel",
               4: "subtraktiv", 5: "jede_2_zeile"}


def bufsave_entry(dir_: int, which: int, blend: int = 0,
                  adjblend: int = 128) -> bytes:
    blob = (struct.pack("<i", dir_) + struct.pack("<i", which)
            + struct.pack("<i", blend) + struct.pack("<i", adjblend))
    return struct.pack("<i", BUFSAVE_ID) + struct.pack("<i", len(blob)) + blob


def entries_of(file_path: Path) -> bytes:
    """Raw bytes of the top-level entries of an .avs (without signature/mode byte)."""
    data = file_path.read_bytes()
    assert data.startswith(SIG), f"kein .avs: {file_path}"
    return data[len(SIG) + 1:]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("target", type=Path)
    ap.add_argument("--raster", type=Path, required=True,
                    help="content that is saved (accepted measuring tool)")
    ap.add_argument("--second", type=Path, required=True,
                    help="second image that is drawn in between")
    args = ap.parse_args()

    raster = entries_of(args.raster)
    second = entries_of(args.second)
    args.target.mkdir(parents=True, exist_ok=True)
    built = 0

    def write(name: str, body: bytes):
        nonlocal built
        (args.target / f"{name}.avs").write_bytes(SIG + b"\x00" + body)
        built += 1

    # --- Full cycle per blend mode ------------------------------------------------
    for blend, bname in sorted(BLEND_NAMES.items()):
        write(f"kreis_b{blend}_{bname}",
                 raster + bufsave_entry(0, 0) + second
                 + bufsave_entry(1, 0, blend))

    # --- All eight buffers: does each write to its own slot? -----------------------
    for n in range(8):
        write(f"buffer_{n}",
                 raster + bufsave_entry(0, n) + second + bufsave_entry(1, n))

    # --- Cross-check: save to 0, restore from 1 — must be EMPTY --------------------
    write("kreuz_0_nach_1",
             raster + bufsave_entry(0, 0) + second + bufsave_entry(1, 1))

    # --- Unwritten buffer: what does a restore without a save deliver? -------------
    write("leer_holen", raster + bufsave_entry(1, 5))
    write("leer_holen_5050", raster + bufsave_entry(1, 5, 1))

    # --- Save only: must NOT change the visible image ------------------------------
    write("nur_sichern", raster + bufsave_entry(0, 0))

    # --- dir >= 2: alternates the direction on every call --------------------------
    write("wechselnd", raster + bufsave_entry(2, 0) + second
             + bufsave_entry(2, 0))

    print(f"{built} probes -> {args.target}")
    print("Expected: every probe ~0 against AvsRef. Also check whether the "
          "probes differ from EACH OTHER — otherwise the test bench does not "
          "exercise the buffer path (rule 6).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
