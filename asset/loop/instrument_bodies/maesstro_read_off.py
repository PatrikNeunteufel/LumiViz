"""Reads the curves of the touchstone "Reference piano" (RP) off MAESSTRO (S150, 31c-6 part 5;
Patrik's decisions PS1 a, PF2 a) and writes them as a reference for the tests.

    python -I asset/loop/instrument_bodies/maesstro_read_off.py <MAESSTRO.pdf> [--bild <folder>]

Source: B. Elie, B. Cotté, X. Boutillon, "Physically-based sound synthesis software for
Computer-Aided-Design of piano soundboards", Acta Acustica 6 (2022) 30 — the PDF is only stored locally
under `projects/apps/LumiViz/docs/modellierung/hammer-saite/quellen/`. Needed are
`pdftoppm` (Poppler), numpy, Pillow.

Writes to `projects/apps/LumiViz/tests/common/TestSupport/werte/`:

- `maesstro_abb6_rp.txt` — Fig. 6 bottom, the blue curve: per "Note index" 1–84 the mean
  mobility after Eq. 12 in dB re 1 s/kg. Index 1 = C1 (MIDI 24): the 84 notes C1–B7 from RT-0425
  appendix A, the text says "notes from C1 to G#7" (PF2 a). Read off at the corners of the line:
  the middle where it is flat, at a peak the upper edge plus half the line width, in a trough the
  lower edge minus half the line width.
- `maesstro_abb5_rp.txt` — Fig. 5, the blue curve: the mode density (Eq. 6, moving average over
  six modes) per frequency, every 50 Hz from 100 to 4950 Hz.

Both pages are rendered at 600 dpi (1 dB in Fig. 6 is 34 px, 0.01 /Hz in Fig. 5 is 16 px);
the frame of each diagram is searched for. `--bild` stores a control image per diagram with the
points read off — look at it first, then believe the reference.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

Image.MAX_IMAGE_PIXELS = None
VALUES = Path(__file__).resolve().parents[3] / "projects/apps/LumiViz/tests/common/TestSupport/werte"


def side_name(pdf, number, folder):
    subprocess.run(["pdftoppm", "-r", "600", "-f", str(number), "-l", str(number), "-png", pdf,
                    str(Path(folder) / "s")], check=True)
    file = next(Path(folder).glob(f"s-*{number}.png"))
    return np.asarray(Image.open(file).convert("RGB")).astype(int)


def frame_x(a, y_top, y_bottom, from_, to):
    """The vertical lines of the frame between the columns `from_` and `to`."""
    dark = a.sum(axis=2) < 450
    columns = dark[int(y_top):int(y_bottom)].sum(axis=0)
    return [x for x in range(from_, min(to, a.shape[1])) if columns[x] > 0.8 * (y_bottom - y_top)]


def control(a, x0, y0, x1, y1, points, file_path):
    image = Image.fromarray(a[int(y0) - 40:int(y1) + 40, int(x0) - 40:int(x1) + 40].astype(np.uint8))
    z = ImageDraw.Draw(image)
    for x, y in points:
        x, y = x - (int(x0) - 40), y - (int(y0) - 40)
        z.ellipse([x - 9, y - 9, x + 9, y + 9], outline=(255, 0, 255), width=3)
    image.resize((image.width // 2, image.height // 2)).save(file_path)


def figure6(a, image):
    """Fig. 6 bottom: y = 2274.5 (-55 dB) to 3131 (-80 dB), index 0 at the left frame, 90 at the right."""
    y55, y80 = 2274.5, 3131.0
    x0 = float(np.mean(frame_x(a, y55 + 300, y80 - 20, 500, 900)))
    x90 = float(np.mean(frame_x(a, y55 + 300, y80 - 20, 4200, 4500)))  # below the legend
    r, g, b = a[:, :, 0], a[:, :, 1], a[:, :, 2]
    blue = (r < 60) & (np.abs(g - 114) < 45) & (np.abs(b - 189) < 50)  # MATLAB (0, 114, 189)
    blue[: int(y55) - 5] = False
    blue[int(y80) + 5:] = False

    def x_px(i):
        return x0 + i * (x90 - x0) / 90.0

    blue[: int(y55 + 9 / 25 * (y80 - y55)), int(x_px(80.5)):] = False  # the legend at the top right

    def run_name(x):
        ys = np.nonzero(blue[:, x])[0]
        if len(ys) == 0:
            return None
        pieces = np.split(ys, np.nonzero(np.diff(ys) > 3)[0] + 1)
        return max(pieces, key=len)

    lengths = [len(l) for l in (run_name(x) for x in range(int(x_px(45)), int(x_px(50)))) if l is not None]
    breadth = float(np.percentile(lengths, 10))
    edges = {}
    for i in range(1, 85):
        for dx in (0, -2, -4):  # the line ends at the last index
            l = run_name(int(round(x_px(i))) + dx)
            if l is not None:
                edges[i] = (float(l[0]), float(l[-1]))
                break
    value_list, points = [], []
    for i in range(1, 85):
        top, bottom = edges[i]
        center = (top + bottom) / 2
        target = [sum(edges[k]) / 2 for k in (i - 1, i + 1) if k in edges]
        y = center
        if bottom - top > 1.5 * breadth and len(target) == 2:
            if all(n > center for n in target):
                y = top + breadth / 2
            elif all(n < center for n in target):
                y = bottom - breadth / 2
        value_list.append((i, -55.0 - (y - y55) / (y80 - y55) * 25.0))
        points.append((x_px(i), y))
    print(f"Fig. 6: frame x {x0:.1f} … {x90:.1f}, line width {breadth:.0f} px")
    if image:
        control(a, x0, y55, x90, y80, points, Path(image) / "maesstro_abb6_kontrolle.png")
    return value_list


def figure5(a, image):
    """Fig. 5: y = 652.5 (0.6 /Hz) to 1641.5 (0 /Hz), 0 Hz at the left frame, 5000 Hz at the right."""
    y06, y0 = 652.5, 1641.5
    frame = frame_x(a, y06 + 20, y0 - 20, 300, a.shape[1])
    left = float(np.mean([x for x in frame if x < 2000]))
    right = float(np.mean([x for x in frame if x > 2000]))
    r, g, b = a[:, :, 0], a[:, :, 1], a[:, :, 2]
    blue = (r < 80) & (b > 150) & (b - g > 50)
    blue[: int(y06) + 5] = False
    blue[int(y0) - 2:] = False
    blue[: int(y0 - 0.38 / 0.6 * (y0 - y06)), : int(left + 0.2 * (right - left))] = False  # Legend

    def x_px(f):
        return left + f / 5000.0 * (right - left)

    value_list, points = [], []
    for f in range(100, 5000, 50):
        ys = np.nonzero(blue[:, int(round(x_px(f))) - 1:int(round(x_px(f))) + 2].any(axis=1))[0]
        if not len(ys):
            raise SystemExit(f"Fig. 5: at {f} Hz no curve")
        y = float(np.median(ys))
        value_list.append((f, (y0 - y) / (y0 - y06) * 0.6))
        points.append((x_px(f), y))
    print(f"Fig. 5: frame x {left:.1f} … {right:.1f}")
    if image:
        control(a, left, y06, right, y0, points, Path(image) / "maesstro_abb5_kontrolle.png")
    return value_list


def main(argv):
    if not argv or argv[0].startswith("--"):
        raise SystemExit(__doc__)
    pdf, image = argv[0], None
    if len(argv) >= 3 and argv[1] == "--bild":
        image = argv[2]
        Path(image).mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        w6 = figure6(side_name(pdf, 9, tmp), image)
    with tempfile.TemporaryDirectory() as tmp:
        w5 = figure5(side_name(pdf, 8, tmp), image)
    header = "# MAESSTRO (Elie et al., Acta Acustica 6 (2022) 30), Reference piano - abgelesen von maesstro_ablesen.py\n"
    (VALUES / "maesstro_abb6_rp.txt").write_text(
        header + "# Abb. 6 unten: Note index (1 = C1 = MIDI 24), mittlere Mobilitaet Gl. 12 in dB re 1 s/kg\n"
        + "".join(f"{i} {db:.2f}\n" for i, db in w6), encoding="utf-8", newline="\n")
    (VALUES / "maesstro_abb5_rp.txt").write_text(
        header + "# Abb. 5: Frequenz in Hz, Modendichte in 1/Hz (Gl. 6, gleitend ueber sechs Moden)\n"
        + "".join(f"{f} {d:.4f}\n" for f, d in w5), encoding="utf-8", newline="\n")
    print(f"written: {VALUES / 'maesstro_abb6_rp.txt'}, {VALUES / 'maesstro_abb5_rp.txt'}")


if __name__ == "__main__":
    main(sys.argv[1:])
