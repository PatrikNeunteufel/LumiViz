# -*- coding: utf-8 -*-
"""Test bench for effect lists: blend in/out, buffers and order (S74).

Usage:
  python make_listprobe_avs.py <target folder> --raster raster.avs --knoten <preset.avs>#<index>

Why a separate one
------------------
The single-node run (`bisect_avs.py --solo`) answers "is this effect
correct". It does NOT answer whether it is APPLIED correctly. Exactly that
tripped up the first grid attempt in S74: the grid placed before a list had
vanished from the result, because the list with `blendin = 1` (Replace) overwrites
the surface beneath it — both renderers delivered black, nothing was
measured. So the list header is no trimming, it decides whether anything
is visible at all.

`02_color extasy` and `07_movin wall` are the cases that need this: no
single node conspicuous on its own, but the whole preset clearly off.

What is checked
---------------
Structure per probe: **grid at root level**, above it a list containing the
node under test. The list header is varied. If a probe deviates,
the cause is the application, not the effect.

List header (r_list.cpp load_config):
  mode byte; bit 0x80 set -> additional int32 that is ORed with mode
  then inblendval, outblendval, bufferin, bufferout, ininvert, outinvert,
  beat_render, beat_render_frames (one int32 each)
  blendin  = (mode >> 8)  & 31
  blendout = ((mode >> 16) & 31) ^ 1

Blend modes (switch use_blendin, r_list.cpp):
  1 Replace · 2 50/50 · 3 Maximum · 4 Additive · 5 Subtractive 1 ·
  6 Subtractive 2 · 7 multiplicative chain · 8 adjustable variant ·
  9 XOR · 10 Adjustable (uses inblendval) · 11 Multiply ·
  12 Buffer (uses bufferin/ininvert) · 13 Minimum
"""
import argparse
import struct
from pathlib import Path

SIG = b"Nullsoft AVS Preset 0.2\x1a"
LIST_ID = -2

BLEND_NAMES = {
    1: "replace", 2: "50_50", 3: "maximum", 4: "additiv",
    5: "subtraktiv1", 6: "subtraktiv2", 7: "multi_kette", 8: "adj_variante",
    9: "xor", 10: "adjustable", 11: "multiply", 12: "buffer", 13: "minimum",
}


def list_entry(blendin: int, blendout: int = 1, inblendval: int = 128,
               outblendval: int = 128, bufferin: int = 0, bufferout: int = 0,
               ininvert: int = 0, outinvert: int = 0,
               child_nodes: bytes = b"") -> bytes:
    """List entry with a written-out header (always the extended format).

    **The upper byte of `mode` carries the size of the extended data** —
    `set_extended_datasize(36)` in the original, and `load_config` reads the eight
    header values ONLY while `pos < get_extended_datasize()+5`. Without this byte
    `ext = 5`, not a single value is read, and the parser runs
    right into the children (symptom S74: "truncated config blob, declared
    128, present 52" — both renderers silently discarded the list and
    therefore delivered identical, meaningless measured values).

    36 is the size of the extended data "+4 cause we fucked up"
    (original comment); the header is thus 1 + 4 + 8*4 = 37 bytes.

    **`blendout` is stored inverted in the field** (`blendout() = ((mode>>16)&31)^1`)
    and the default here is 1 = Replace. With 0 the list does render internally,
    but its result is never written back — only what was there before stays
    visible. A second pitfall of the same kind as the missing
    data size: the probe then dutifully measures the same value across all
    blend modes and looks like a passed test.
    """
    mode = (((blendin & 31) << 8) | (((blendout ^ 1) & 31) << 16)
            | (36 << 24))
    header = (bytes([(mode & 0xFF) | 0x80])
            + struct.pack("<i", mode)
            + struct.pack("<i", inblendval)
            + struct.pack("<i", outblendval)
            + struct.pack("<i", bufferin)
            + struct.pack("<i", bufferout)
            + struct.pack("<i", ininvert)
            + struct.pack("<i", outinvert)
            + struct.pack("<i", 0)      # beat_render
            + struct.pack("<i", 0))     # beat_render_frames
    body = header + child_nodes
    return struct.pack("<i", LIST_ID) + struct.pack("<i", len(body)) + body


def parse_entries(data: bytes, pos: int, end: int):
    """Like bisect_avs.parse_entries — here only for cutting out one node."""
    entries = []
    while pos + 8 <= end:
        eid = struct.unpack_from("<i", data, pos)[0]
        hdr = pos + 4
        if eid >= 16384:
            hdr += 32
        length = struct.unpack_from("<i", data, hdr)[0]
        blob_end = hdr + 4 + length
        if length < 0 or blob_end > end:
            break
        entries.append((eid, data[pos:blob_end]))
        pos = blob_end
    return entries


def get_node(spec: str) -> bytes:
    """`<preset.avs>#<index>` -> raw bytes of the top-level entry."""
    file_path, _, idx = spec.rpartition("#")
    data = Path(file_path).read_bytes()
    assert data.startswith(SIG), f"kein .avs: {file_path}"
    entries = parse_entries(data, len(SIG) + 1, len(data))
    return entries[int(idx)][1]


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("ziel", type=Path)
    ap.add_argument("--raster", type=Path, required=True)
    ap.add_argument("--knoten", required=True,
                    help="<preset.avs>#<top-level-index> — the node under test")
    ap.add_argument("--reihenfolge", action="store_true",
                    help="additionally create both orders of grid/node")
    args = ap.parse_args()

    rdata = args.raster.read_bytes()
    assert rdata.startswith(SIG), "Raster ist kein .avs"
    raster = rdata[len(SIG) + 1:]          # Strip signature + root mode byte
    knoten = get_node(args.knoten)
    args.ziel.mkdir(parents=True, exist_ok=True)

    built = []
    # --- Blend in: grid at root level, list with the node above it ----------------
    for bi, name in sorted(BLEND_NAMES.items()):
        file = args.ziel / f"blendin_{bi:02d}_{name}.avs"
        file.write_bytes(SIG + b"\x00" + raster
                          + list_entry(blendin=bi, child_nodes=knoten))
        built.append(file.name)

    # --- Adjustable over the whole scale: same mode, different strength -----------
    for val in (0, 64, 128, 192, 255):
        file = args.ziel / f"adjustable_{val:03d}.avs"
        file.write_bytes(SIG + b"\x00" + raster
                          + list_entry(blendin=10, inblendval=val, child_nodes=knoten))
        built.append(file.name)

    # --- Buffer: blendin 12 takes the mask from global buffer N -------------------
    # The buffer is UNWRITTEN here. That is intentional: what an unset
    # buffer delivers is itself a contract (original: zeroed), and exactly
    # such initial states tend to diverge between replica and original.
    # Buffer cycles with save/restore come as a separate
    # test bench as soon as this one is green.
    for buf in (0, 1, 2):
        for inv in (0, 1):
            file = args.ziel / f"buffer_{buf}_inv{inv}.avs"
            file.write_bytes(SIG + b"\x00" + raster
                              + list_entry(blendin=12, bufferin=buf,
                                           ininvert=inv, child_nodes=knoten))
            built.append(file.name)

    # --- Order: both arrangements in the SAME list context ------------------------
    if args.reihenfolge:
        for bi in (1, 2, 4):
            for tag, child_nodes in (("raster_dann_knoten", raster + knoten),
                                ("knoten_dann_raster", knoten + raster)):
                file = args.ziel / f"reihenfolge_{bi:02d}_{tag}.avs"
                file.write_bytes(SIG + b"\x00" + list_entry(blendin=bi,
                                                             child_nodes=child_nodes))
                built.append(file.name)

    print(f"{len(built)} probes -> {args.ziel}")
    print("Expected: EVERY probe must give ~0 against AvsRef. Where it does not, "
          "the difference lies in the blending, not in the effect.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
