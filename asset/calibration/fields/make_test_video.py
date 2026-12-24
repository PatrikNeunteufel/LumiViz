# -*- coding: utf-8 -*-
"""Erzeugt `testvideo.avi` — das Test-Asset des AVI-Knotens (Strang E, S54).

Der AVI-Effekt dekodiert ueber **Video for Windows** (`AVIFileOpenA` /
`AVIStreamGetFrame`), dieselbe Schnittstelle wie das Original — deshalb genuegt
ein UNKOMPRIMIERTES RGB-AVI, das sich von Hand schreiben laesst. Keine externe
Bibliothek, kein Codec.

Aufbau (RIFF):
    RIFF 'AVI '
      LIST 'hdrl'  avih (Kopf) + LIST 'strl' (strh Stream, strf Bitmap)
      LIST 'movi'  je Frame ein '00db'-Block, unkomprimiert, bottom-up
      idx1         Index — VfW braucht ihn, sonst liefert AVIStreamGetFrame nichts

Inhalt: acht Frames, in denen ein heller Balken von links nach rechts wandert,
auf wechselndem Grund. So zeigt sich BEIDES: dass ueberhaupt ein Bild kommt
(Balken) und dass die Zeit laeuft (Position) — damit werden `speedMs`,
`persist` und `adapt` unterscheidbar.

Erzeugt werden ZWEI Dateien, 32- und 24-bittig. 24 Bit ist bei unkomprimierten
AVIs der Normalfall, und genau die verwarf `runAvi` bis S55 stillschweigend
(`bih->biBitCount == 32`): der Knoten oeffnete die Datei, las Frames und
zeichnete nichts. VfW liefert solche Dateien einwandfrei — nachgemessen ueber
ctypes, AVIFileOpenA/AVIFileGetStream/AVIStreamGetFrame geben alle acht Frames
heraus. Seit dem Fix zeichnet der Renderer beide Tiefen; `testvideo24.avi` ist
der Waechter dafuer (s. HANDWERK `avi.filename` in make_field_probes.py).

Aufruf:  python make_test_video.py
"""
from __future__ import annotations

import struct
from pathlib import Path

WIDTH, HEIGHT, FRAMES, FPS = 32, 32, 8, 10


def row_length(bits: int) -> int:
    """DIB-Zeilen sind auf 4 Bytes aufgerundet."""
    return ((WIDTH * (bits // 8)) + 3) & ~3


def frame_bytes(i: int, bits: int) -> bytes:
    """Ein Frame als bottom-up BGR(X) — wandernder Balken auf Wechselgrund."""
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
    # AVIStreamHeader ohne die beiden FOURCC am Anfang: dwFlags, wPriority,
    # wLanguage, dwInitialFrames, dwScale, dwRate, dwStart, dwLength,
    # dwSuggestedBufferSize, dwQuality, dwSampleSize — dann rcFrame (4 short).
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
