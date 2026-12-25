# -*- coding: utf-8 -*-
"""Creates `testvideo.avi` — the test asset of the AVI node (strand E, S54).

The AVI effect decodes via **Video for Windows** (`AVIFileOpenA` /
`AVIStreamGetFrame`), the same interface as the original — so an
UNCOMPRESSED RGB AVI is enough, which can be written by hand. No external
library, no codec.

Structure (RIFF):
    RIFF 'AVI '
      LIST 'hdrl'  avih (header) + LIST 'strl' (strh stream, strf bitmap)
      LIST 'movi'  one '00db' block per frame, uncompressed, bottom-up
      idx1         index — VfW needs it, otherwise AVIStreamGetFrame delivers nothing

Content: eight frames in which a bright bar moves from left to right,
on a changing ground. This shows BOTH: that an image arrives at all
(bar) and that time is running (position) — which makes `speedMs`,
`persist` and `adapt` distinguishable.

TWO files are created, 32 and 24 bits. 24 bits is the normal case for
uncompressed AVIs, and exactly those `runAvi` silently discarded until S55
(`bih->biBitCount == 32`): the node opened the file, read frames and
drew nothing. VfW delivers such files perfectly — verified via
ctypes, AVIFileOpenA/AVIFileGetStream/AVIStreamGetFrame return all eight
frames. Since the fix the renderer draws both depths; `testvideo24.avi` is
the guard for that (see HANDCRAFTED `avi.filename` in make_field_probes.py).

Usage:  python make_test_video.py
"""
from __future__ import annotations

import struct
from pathlib import Path

WIDTH, HEIGHT, FRAMES, FPS = 32, 32, 8, 10


def row_length(bits: int) -> int:
    """DIB rows are rounded up to 4 bytes."""
    return ((WIDTH * (bits // 8)) + 3) & ~3


def frame_bytes(i: int, bits: int) -> bytes:
    """One frame as bottom-up BGR(X) — moving bar on a changing ground."""
    x0 = (i * WIDTH) // FRAMES
    reason = (32, 32, 48) if i % 2 == 0 else (48, 32, 32)
    fill_image = b"\x00" * (row_length(bits) - WIDTH * (bits // 8))
    rows = []
    for _ in range(HEIGHT):
        px = bytearray()
        for x in range(WIDTH):
            r, g, b = (255, 240, 80) if x0 <= x < x0 + 6 else reason
            px += bytes((b, g, r, 0)) if bits == 32 else bytes((b, g, r))
        rows.append(bytes(px) + fill_image)
    return b"".join(reversed(rows))  # bottom-up


def list_(id_: bytes, content: bytes) -> bytes:
    return b"LIST" + struct.pack("<I", len(content) + 4) + id_ + content


def block(id_: bytes, content: bytes) -> bytes:
    pad = b"\x00" if len(content) % 2 else b""
    return id_ + struct.pack("<I", len(content)) + content + pad


def write(bits: int, target_path: Path) -> None:
    IMAGE_SIZE = row_length(bits) * HEIGHT
    avih = struct.pack("<14I", 1000000 // FPS, IMAGE_SIZE * FPS, 0,
                       0x10,            # AVIF_HASINDEX
                       FRAMES, 0, 1, IMAGE_SIZE, WIDTH, HEIGHT, 0, 0, 0, 0)
    # AVIStreamHeader without the two FOURCC at the start: dwFlags, wPriority,
    # wLanguage, dwInitialFrames, dwScale, dwRate, dwStart, dwLength,
    # dwSuggestedBufferSize, dwQuality, dwSampleSize — then rcFrame (4 short).
    strh = (b"vids" + b"DIB " +
            struct.pack("<I2H8I", 0, 0, 0, 0, 1, FPS, 0, FRAMES, IMAGE_SIZE,
                        0xFFFFFFFF, 0)
            + struct.pack("<4h", 0, 0, WIDTH, HEIGHT))
    strf = struct.pack("<I2i2H6I", 40, WIDTH, HEIGHT, 1, bits, 0, IMAGE_SIZE, 0, 0, 0, 0)
    hdrl = list_(b"hdrl", block(b"avih", avih) +
                 list_(b"strl", block(b"strh", strh) + block(b"strf", strf)))

    data, index, offset = b"", b"", 4
    for i in range(FRAMES):
        raw = frame_bytes(i, bits)
        data += block(b"00db", raw)
        index += b"00db" + struct.pack("<3I", 0x10, offset, len(raw))  # AVIIF_KEYFRAME
        offset += len(raw) + 8

    code_body = b"AVI " + hdrl + list_(b"movi", data) + block(b"idx1", index)
    target_path.write_bytes(b"RIFF" + struct.pack("<I", len(code_body)) + code_body)
    print(f"{target_path.name}: {target_path.stat().st_size} Bytes, {bits} Bit, "
          f"{FRAMES} Frames {WIDTH}x{HEIGHT} @ {FPS} fps")


def main() -> None:
    here = Path(__file__).parent
    write(32, here / "testvideo.avi")
    write(24, here / "testvideo24.avi")


if __name__ == "__main__":
    main()
