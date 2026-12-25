"""Creates the build plan of the soundboard of a Steinway D from RT-0425 (S147, stage 31c-1;
Patrik's decisions BM1 a, BM2 a, BM3 a, GB1 a).

    python -I asset/loop/instrument_bodies/make_steinway_d.py <RT-0425.pdf> [--ziel <folder>] [--bild <file.png>]
    python -I asset/loop/instrument_bodies/make_steinway_d.py <RT-0425.pdf> --maesstro <MAESSTRO.pdf> [--ziel <folder>] [--bild <file.png>]

With `--maesstro` (S150, PF1 a, PF2 a) the touchstone of MAESSTRO is created instead of the Steinway
(Elie, Cotte & Boutillon, Acta Acustica 6 (2022) 30, "RP"): `maesstro_rp.lvinstbodyplan`, by
default under the test data `projects/apps/LumiViz/tests/common/TestSupport/koerper/` (not
bundled). Outline, rib lines and bridge points as in the Steinway; plate 8 mm, two bridges
(bass 60 mm for the keys 21–40, treble 20 mm for 41–108, 32 mm wide each; the hook of
RT-0425 is dropped), ribs without tapering 27 → 17 mm high and 25 → 21 mm wide, grain 135
degrees, Sitka and beech from Tab. 2 with η = 2 %. `--bild` then lays the touchstone over Fig. 4 (a)
(outline orange, ribs black, bass bridge red, treble bridge purple, Rib15 from the list of the
user interface light blue) and measures number, angle and distance of the ribs of MAESSTRO in the image.
The same run writes the three variants from MAESSTRO §3.2 (S151, stage 31c-8, VA1 a) next to it:
`maesstro_mp1` (plate 16 mm), `maesstro_mp2` (double rib distance — every second rib from
the bass rib on, 9 of 17 as in Fig. 4 b), `maesstro_mp3` (without ribs); with `--bild` MP2 is
additionally laid over Fig. 4 (b) (`<image>_mp2.png`).

Source: J. Chabassier, M. Duruflé, "Physical parameters for piano modeling", Inria RT-0425
(2012), hal-00688679 — the PDF is only stored locally under
`projects/apps/LumiViz/docs/modellierung/hammer-saite/quellen/` (not in the repo). Needed
are `pdftotext` and `pdfimages` (Poppler), plus numpy, scipy, Pillow.

Writes `steinway_d.lvinstbodyplan` (format `lumiviz-instrument-body-plan`, version 2) next to
this script or to `--ziel`, plus the two glass soundboards from the Steinway (S151, stage 31c-8,
GB1 a, GL1 a): `steinway_d_glass` (thickness as for wood) and `steinway_d_glass_same_mass` (same mass
of the plate). No randomness: two runs yield the same file.
**The file in the repo is authoritative, not a new run** — first write to a copy with `--ziel`
and compare.

What comes from where:

- **Outline:** Fig. 2 (a), the only view without axes — (c) and (d) cut the soundboard off at
  the axes (at the bottom right B7 is at y = -0.03 m). (a) is placed such that the
  bridge points from appendix A lie on its bridge (magenta) and the rim of (c), where it is not
  cut off, on its rim (two supports; scale and offset per axis).
- **Axes of (c) and (d):** 290 px/m in both directions; x = 0.2 m at the tick 276.5 px,
  y = 0 at 617.5 px (ticks on the right every 58 px = 0.2 m). One pixel is about 3.4 mm.
- **Thickness of the plate:** Fig. 2 (c), color against the color scale of the image (6–10 mm; the
  caption says "AU", the scale carries numbers), per cell of 2 cm the median; cells
  below ribs and bridge from the neighbors, cells outside (c) from the nearest value.
  §2.1 says "between 6 mm and 9 mm"; the image shows up to 9.9 mm in the center.
- **Ribs and bridge:** Fig. 2 (d), color against its scale (0.01–0.09 m) = thickness **total**
  (plate and rib, this is how RT-0425 computes); the height of the rib is total minus plate at
  the same position. Ribs: direction from the sharpest clustering, per rib the longest
  piece (the bridge crosses), nine support points. Bridge: one stroke from the end of the bass arm via the
  hook into the treble; where (d) cuts it off, extended from (a) (height there like the
  last value). Outliers (crossings) by a moving median.
- **Widths:** RT-0425 gives none. Ribs 25 mm (bass) to 21 mm (treble), bridge 32 mm —
  MAESSTRO Tab. 1 (Elie, Cotté & Boutillon 2022), BM2 a.
- **Wood:** Chabassier, Joly & Chaigne 2013 (JASA) Tab. I, "Spruce for the table and the
  ribs, Beech for the bridge" — the second spruce row of RT-0425 §2.1. Loss factor 0 =
  not specified (the modal damping after RT-0425 Eq. 1 is set by 31c-5).
- **Grain:** transverse to the ribs (assumption: in piano making ribs run across the grain);
  MAESSTRO sets 135 degrees for its simplified Steinway D.
- **Bridge points:** RT-0425 appendix A (x0, y0) for C1 … B7 (appendix B carries the same values).
  A0, A#0, B0 and C8 are missing there: extended along the bridge, at the distance of the three
  nearest notes, source "extended along the bridge".
- **Listening points** (S148, BM6 a, BM6-1 a): a stereo pair `left`/`right` 12 cm above the strings
  (the readme of *Salamander*: "~12cm above the strings"), above the bridge points of the keys
  at the first and third quarter of the keyboard (MIDI 43 and 86). z above the mid-plane of the
  plate: half the plate thickness plus the height of the bridge there plus 12 cm.
"""
import copy
import json
import re
import subprocess
import sys
import tempfile
from collections import deque
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage, optimize, spatial

# --- Calibration of Fig. 2 (c) and (d) ------------------------------------------------
PX_PER_M = 290.0
X_REFERENCE_PX, X_REFERENCE_M = 276.5, 0.2
Y_NULL_PX = 617.5
FRAME_FIELDS = (233, 55, 623, 621)  # x0, y0, x1, y1 inside
SCALE_X = 676
GRID_M = 0.02
RIM_THICKNESS = 0.006  # §2.1: 6 mm at the rim
MICROPHONE_ABOVE_STRINGS = 0.12  # Salamander: „~12cm above the strings" (BM6-1 a)

NOTES = {"C": 0, "Cd": 1, "D": 2, "Dd": 3, "E": 4, "F": 5, "Fd": 6, "G": 7, "Ab": 8, "A": 9, "Ad": 10, "B": 11}


def piano_key(name):
    m = re.match(r"^([A-G](?:d|b)?)(\d)$", name)
    return 12 * (int(m.group(2)) + 1) + NOTES[m.group(1)]


# --- Bridge points from appendix A -----------------------------------------------------
def bridge_points(pdf):
    count = re.compile(r"^-?\d\.\d\d$")
    note = re.compile(r"^[A-G](?:d|b)?\d$")
    points = {}
    for side_name in range(11, 19):  # Appendix A
        text = subprocess.run(["pdftotext", "-layout", "-f", str(side_name), "-l", str(side_name), pdf, "-"],
                              capture_output=True, text=True, encoding="latin-1", check=True).stdout
        block = None
        blocks = []
        for row in text.splitlines():
            parts = row.split()
            if "Note" in parts:
                block = {"noten": [t for t in parts[parts.index("Note") + 1:] if note.match(t)], "reihen": []}
                blocks.append(block)
            elif block is not None:
                block["reihen"].append([t for t in parts if count.match(t)])
        for b in blocks:
            series = [r for r in b["reihen"] if len(r) == len(b["noten"]) and b["noten"]]
            if len(series) < 2:
                continue
            for n, x, y in zip(b["noten"], series[-2], series[-1]):
                points[piano_key(n)] = (float(x), float(y))
    if sorted(points) != list(range(24, 108)):
        raise SystemExit(f"Appendix A: expected C1 … B7 (84 notes), found {len(points)}")
    return points


# --- Images ----------------------------------------------------------------------------
def images(pdf, folder):
    subprocess.run(["pdfimages", "-f", "9", "-l", "9", "-png", pdf, str(Path(folder) / "b")], check=True)

    def load(top, bottom):
        a = np.asarray(Image.open(Path(folder) / top).convert("RGB")).astype(int)
        b = np.asarray(Image.open(Path(folder) / bottom).convert("RGB")).astype(int)
        return np.vstack([a, b])

    a = np.asarray(Image.open(Path(folder) / "b-000.png").convert("RGB")).astype(int)
    return a, load("b-002.png", "b-003.png"), load("b-004.png", "b-005.png")


def px_to_m(px, py):
    return X_REFERENCE_M + (px - X_REFERENCE_PX) / PX_PER_M, (Y_NULL_PX - py) / PX_PER_M


def m_to_px(x, y):
    return X_REFERENCE_PX + (x - X_REFERENCE_M) * PX_PER_M, Y_NULL_PX - y * PX_PER_M


def inner_frame(shape):
    m = np.zeros(shape, bool)
    x0, y0, x1, y1 = FRAME_FIELDS
    m[y0:y1 + 1, x0:x1 + 1] = True
    return m


def color_table(image, y0, y1, number_value):
    colors = np.array([image[py, SCALE_X - 3:SCALE_X + 4].mean(axis=0) for py in range(y0, y1 + 1)])
    return colors, np.array([number_value(py) for py in range(y0, y1 + 1)])


def values_from_color(image, colors, value_list, mask, limit=30.0):
    result = np.full(image.shape[:2], np.nan)
    ys, xs = np.nonzero(mask)
    pix = image[ys, xs].astype(float)
    for k in range(0, len(ys), 20000):
        p = pix[k:k + 20000]
        d = ((p[:, None, :] - colors[None, :, :]) ** 2).sum(axis=2)
        i = d.argmin(axis=1)
        ok = np.sqrt(d[np.arange(len(i)), i]) < limit
        result[ys[k:k + 20000], xs[k:k + 20000]] = np.where(ok, value_list[i], np.nan)
    return result


def edge_course(mask):
    ys, xs = np.nonzero(mask)
    start = (int(xs[np.argmin(ys * 10000 + xs)]), int(ys.min()))
    to_value = [(1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1)]
    h, w = mask.shape
    tension = [start]
    current, direction = start, 6
    for _ in range(200000):
        for k in range(8):
            r = (direction + 6 + k) % 8
            nx, ny = current[0] + to_value[r][0], current[1] + to_value[r][1]
            if 0 <= nx < w and 0 <= ny < h and mask[ny, nx]:
                current, direction = (nx, ny), r
                break
        if current == start:
            break
        tension.append(current)
    return tension


def simplified(points, tolerance):
    if len(points) < 3:
        return points
    a, b = np.array(points[0], float), np.array(points[-1], float)
    from_ = b - a
    n = np.hypot(*from_)
    point_distances = [abs(from_[0] * (p[1] - a[1]) - from_[1] * (p[0] - a[0])) / n if n > 0 else np.hypot(p[0] - a[0], p[1] - a[1])
            for p in points[1:-1]]
    k = int(np.argmax(point_distances)) + 1
    if point_distances[k - 1] > tolerance:
        return simplified(points[:k + 1], tolerance)[:-1] + simplified(points[k:], tolerance)
    return [points[0], points[-1]]


def sliding_median(value_list, breadth):
    v = np.array(value_list, float)
    result = v.copy()
    h = breadth // 2
    for k in range(len(v)):
        window = v[max(0, k - h):k + h + 1]
        window = window[~np.isnan(window)]
        if len(window):
            result[k] = np.median(window)
    return result


# --- Plate from (c) --------------------------------------------------------------------
def plate_from_c(c):
    white = (c > 245).all(axis=2)
    frame = inner_frame(white.shape)
    sx, sy = (int(round(v)) for v in m_to_px(1.3, 1.85))
    marker, _ = ndimage.label(white & frame)
    plate = frame & ~(marker == marker[sy, sx])
    plate = ndimage.binary_opening(plate, iterations=1)
    marker, n = ndimage.label(plate)
    plate = marker == 1 + np.argmax(ndimage.sum(plate, marker, range(1, n + 1)))
    fc, wc = color_table(c, 54, 624, lambda py: 10e-3 - (py - 53.75) / 143.0 * 1e-3)
    value_list = values_from_color(c, fc, wc, plate & ~white)
    return plate, value_list


# --- Ribs and bridge from (d) ----------------------------------------------------------
def ribs_from_d(values_d, mask):
    ys, xs = np.nonzero(mask)
    best = None
    for degree in np.arange(-50.0, -15.0, 0.25):  # they rise to the right: negative in the image
        w = np.radians(degree)
        transverse = -xs * np.sin(w) + ys * np.cos(w)
        h, _ = np.histogram(transverse, bins=np.arange(transverse.min(), transverse.max() + 2, 2.0))
        sharpness = float((h.astype(float) ** 2).sum())
        if best is None or sharpness > best[0]:
            best = (sharpness, degree)
    w = np.radians(best[1])
    longitudinal = xs * np.cos(w) + ys * np.sin(w)
    transverse = -xs * np.sin(w) + ys * np.cos(w)
    h, edges = np.histogram(transverse, bins=np.arange(transverse.min() - 1, transverse.max() + 3, 1.0))
    smooth = ndimage.uniform_filter1d(h.astype(float), 5)
    peaks = []
    for k in range(2, len(smooth) - 2):
        if smooth[k] == smooth[k - 2:k + 3].max() and smooth[k] > 0.25 * smooth.max():
            if peaks and k - peaks[-1] < 10:
                if smooth[k] > smooth[peaks[-1]]:
                    peaks[-1] = k
            else:
                peaks.append(k)
    rib_list = []
    all_ys, all_xs = np.indices(mask.shape)
    all_ys, all_xs = all_ys.ravel(), all_xs.ravel()
    qa = -all_xs * np.sin(w) + all_ys * np.cos(w)
    la = all_xs * np.cos(w) + all_ys * np.sin(w)
    on_rib = np.zeros(mask.shape, bool)
    for k in peaks:
        q = (edges[k] + edges[k + 1]) / 2
        is_open = np.abs(transverse - q) < 4
        l = np.sort(longitudinal[is_open])
        if len(l) < 20:
            continue
        pieces = np.split(l, np.nonzero(np.diff(l) > 25)[0] + 1)  # the bridge crosses: up to 25 px
        piece = max(pieces, key=lambda s: s[-1] - s[0])
        a, b = piece[0], piece[-1]
        points, total = [], []
        for t in np.linspace(a, b, 9):
            px = t * np.cos(w) - q * np.sin(w)
            py = t * np.sin(w) + q * np.cos(w)
            window = is_open & (np.abs(longitudinal - t) < 6)
            v = values_d[ys[window], xs[window]]
            v = v[~np.isnan(v)]
            points.append(px_to_m(px, py))
            total.append(float(np.median(v)) if len(v) else np.nan)
        rib_list.append({"punkte": points, "gesamt": sliding_median(total, 3)})
        on_all = (np.abs(qa - q) < 5) & (la > a - 30) & (la < b + 30)
        on_rib[all_ys[on_all], all_xs[on_all]] = True
    return -best[1], rib_list, on_rib


def bridge_from_d(values_d, core, connected_mask):
    marker, n = ndimage.label(connected_mask, structure=np.ones((3, 3)))
    mask = marker == 1 + np.argmax(ndimage.sum(connected_mask, marker, range(1, n + 1)))
    ys, xs = np.nonzero(mask)
    amount = set(zip(xs.tolist(), ys.tolist()))

    def bfs(start):
        dist = {start: 0}
        q = deque([start])
        while q:
            p = q.popleft()
            for dx in (-1, 0, 1):
                for dy in (-1, 0, 1):
                    nb = (p[0] + dx, p[1] + dy)
                    if nb in amount and nb not in dist:
                        dist[nb] = dist[p] + 1
                        q.append(nb)
        return dist

    d0 = bfs((int(xs[0]), int(ys[0])))
    end = max(d0, key=lambda p: (d0[p], p))
    d = bfs(end)
    groups = {}
    for p, s in d.items():
        groups.setdefault(s // 6, []).append(p)
    line_shape, total = [], []
    for k in sorted(groups):
        g = np.array(sorted(groups[k]))
        g = g[core[g[:, 1], g[:, 0]]]
        if len(g) < 3:
            continue  # a crossing with a rib
        line_shape.append(px_to_m(g[:, 0].mean(), g[:, 1].mean()))
        v = values_d[g[:, 1], g[:, 0]]
        v = v[~np.isnan(v)]
        total.append(float(np.median(v)) if len(v) else np.nan)
    return line_shape, list(sliding_median(total, 7))


# --- Overlay Fig. 2 (a) ----------------------------------------------------------------
def outline_from_a(a, points_m, rim_c_m):
    magenta = (a[:, :, 0] > 180) & (a[:, :, 2] > 180) & (a[:, :, 1] < 170)
    brett = ndimage.binary_fill_holes(ndimage.binary_opening(a.sum(axis=2) < 700, iterations=1))
    marker, n = ndimage.label(brett)
    brett = marker == 1 + np.argmax(ndimage.sum(brett, marker, range(1, n + 1)))
    rim = brett & ~ndimage.binary_erosion(brett)
    field_list = (ndimage.distance_transform_edt(~magenta), ndimage.distance_transform_edt(~rim))

    def placement(t, pm):
        return t[0] * pm[:, 0] + t[1], -t[2] * pm[:, 1] + t[3]

    def cost(t):
        sum_ = 0.0
        for pm, field in zip((points_m, rim_c_m), field_list):
            px, py = placement(t, pm)
            if not ((px >= 0) & (px < a.shape[1] - 1) & (py >= 0) & (py < a.shape[0] - 1)).all():
                return 1e9
            sum_ += float(ndimage.map_coordinates(field, [py, px], order=1).mean())
        return sum_

    t = optimize.minimize(cost, [236.0, 12.0, 233.0, 468.0], method="Nelder-Mead",
                          options={"xatol": 1e-3, "fatol": 1e-4, "maxiter": 4000}).x
    tension = edge_course(brett)
    outline_px = simplified(tension + [tension[0]], 0.6)[:-1]
    contour = [((px - t[1]) / t[0], (t[3] - py) / t[2]) for px, py in outline_px]
    ys_m, xs_m = np.nonzero(magenta)
    magenta_m = np.column_stack([(xs_m - t[1]) / t[0], (t[3] - ys_m) / t[2]])
    for pm, field, name in ((points_m, field_list[0], "Stegpunkte zum Steg von (a)"), (rim_c_m, field_list[1], "Rand (c) zum Rand (a)")):
        px, py = placement(t, pm)
        dd = ndimage.map_coordinates(field, [py, px], order=1) / t[0]
        print(f"  {name}: Median {np.median(dd) * 1e3:.1f} mm, largest {dd.max() * 1e3:.1f} mm")
    return contour, magenta_m


# --- Build plan ------------------------------------------------------------------------
def distance_to_line(p, line_shape):
    best = np.inf
    for k in range(len(line_shape) - 1):
        a, b = np.array(line_shape[k]), np.array(line_shape[k + 1])
        from_ = b - a
        t = np.clip(np.dot(np.array(p) - a, from_) / max(np.dot(from_, from_), 1e-12), 0.0, 1.0)
        best = min(best, float(np.hypot(*(np.array(p) - (a + t * from_)))))
    return best


def position_on_line(p, line_shape):
    """Arc length of the nearest point of the line."""
    best, s_best, s = np.inf, 0.0, 0.0
    for k in range(len(line_shape) - 1):
        a, b = np.array(line_shape[k]), np.array(line_shape[k + 1])
        from_ = b - a
        l = float(np.hypot(*from_))
        t = np.clip(np.dot(np.array(p) - a, from_) / max(l * l, 1e-12), 0.0, 1.0)
        d = float(np.hypot(*(np.array(p) - (a + t * from_))))
        if d < best:
            best, s_best = d, s + t * l
        s += l
    return s_best


def point_on_line(s, line_shape):
    for k in range(len(line_shape) - 1):
        a, b = np.array(line_shape[k]), np.array(line_shape[k + 1])
        l = float(np.hypot(*(b - a)))
        if s <= l or k == len(line_shape) - 2:
            return tuple(a + (b - a) * min(max(s, 0.0), l) / l)
        s -= l
    return tuple(line_shape[-1])


def value_on_line(p, line_shape, value_list):
    """The value at the nearest point of the line, linear between its support points."""
    best, v_best = np.inf, value_list[0]
    for k in range(len(line_shape) - 1):
        a, b = np.array(line_shape[k]), np.array(line_shape[k + 1])
        from_ = b - a
        t = float(np.clip(np.dot(np.array(p) - a, from_) / max(np.dot(from_, from_), 1e-12), 0.0, 1.0))
        d = float(np.hypot(*(np.array(p) - (a + t * from_))))
        if d < best:
            best, v_best = d, value_list[k] + t * (value_list[k + 1] - value_list[k])
    return v_best


def inner(contour, p):
    inside = False
    n = len(contour)
    for k in range(n):
        (ax, ay), (bx, by) = contour[k], contour[k - 1]
        if (ay > p[1]) != (by > p[1]) and p[0] < (bx - ax) * (p[1] - ay) / (by - ay) + ax:
            inside = not inside
    return inside


def round_(z, positions=5):
    return float(round(z, positions))


def build(pdf, image_path=None):
    points = bridge_points(pdf)
    with tempfile.TemporaryDirectory() as tmp:
        a, c, d = images(pdf, tmp)

    plate_px, values_c = plate_from_c(c)
    fd, wd = color_table(d, 53, 615, lambda py: 0.09 - (py - 54.0) / 71.5 * 0.01)
    colorful_d = inner_frame(d.shape[:2]) & ~(d > 245).all(axis=2)
    values_d = values_from_color(d, fd, wd, colorful_d)
    coarse_bridge = colorful_d & (values_d >= 0.042)
    ribs_mask = colorful_d & (values_d < 0.042) & ~ndimage.binary_dilation(coarse_bridge, iterations=2)
    rib_angle, ribs, on_rib = ribs_from_d(values_d, ribs_mask)
    bridge_mask = ndimage.binary_opening(colorful_d & ~(on_rib & (values_d < 0.045)), iterations=1)
    bridge_core = bridge_mask & (ndimage.distance_transform_edt(bridge_mask) >= 2.0)
    bridge_connected = ndimage.binary_closing(bridge_core, structure=np.ones((3, 3)), iterations=6) & inner_frame(d.shape[:2])
    bridge, bridge_total = bridge_from_d(values_d, bridge_core, bridge_connected)

    print("Fig. 2 (a) placed:")
    path_c = edge_course(plate_px)
    rim_c = np.array([px_to_m(*p) for p in path_c[::2]])
    rim_c = rim_c[(rim_c[:, 0] > 0.08) & (rim_c[:, 0] < 1.36) & (rim_c[:, 1] > 0.04) & (rim_c[:, 1] < 1.92)]
    p_m = np.array([points[k] for k in sorted(points)])
    contour, magenta_m = outline_from_a(a, p_m, rim_c)

    # place the bridge such that it begins at the end of the bass arm and ends in the treble
    if np.hypot(*(np.array(bridge[0]) - p_m[-1])) < np.hypot(*(np.array(bridge[-1]) - p_m[-1])):
        bridge, bridge_total = bridge[::-1], bridge_total[::-1]
    end = np.array(bridge[-1])
    direction = end - np.array(bridge[-4])
    direction /= np.hypot(*direction)
    t = (magenta_m - end) @ direction
    transverse = np.abs((magenta_m - end) @ np.array([-direction[1], direction[0]]))
    advance = magenta_m[(t > 0.005) & (transverse < 0.06)]
    tw = (advance - end) @ direction
    for k in range(1, 30):
        im = advance[(tw > (k - 1) * 0.01) & (tw <= k * 0.01)]
        if len(im) < 3:
            break
        bridge.append(tuple(im.mean(axis=0)))
        bridge_total.append(bridge_total[-1])
    bridge_px = simplified([m_to_px(*p) for p in bridge], 0.5)
    keep = [min(range(len(bridge)), key=lambda i: np.hypot(*(np.array(m_to_px(*bridge[i])) - q))) for q in bridge_px]
    bridge = [bridge[i] for i in keep]
    bridge_total = [bridge_total[i] for i in keep]

    # Thickness grid over the whole outline
    um = np.array(contour)
    x0, y0 = um.min(axis=0)
    x1, y1 = um.max(axis=0)
    nx, ny = int(np.ceil((x1 - x0) / GRID_M)), int(np.ceil((y1 - y0) / GRID_M))
    origin_point = (x0 + GRID_M / 2, y0 + GRID_M / 2)
    raw = np.full((ny, nx), np.nan)
    inside = np.zeros((ny, nx), bool)
    r = GRID_M * PX_PER_M / 2
    for j in range(ny):
        for i in range(nx):
            xm, ym = origin_point[0] + i * GRID_M, origin_point[1] + j * GRID_M
            inside[j, i] = inner(contour, (xm, ym))
            if not inside[j, i]:
                continue
            px, py = m_to_px(xm, ym)
            ya, yb, xa, xb = int(py - r), int(py + r) + 1, int(px - r), int(px + r) + 1
            if ya < FRAME_FIELDS[1] or xa < FRAME_FIELDS[0] or yb > FRAME_FIELDS[3] or xb > FRAME_FIELDS[2]:
                continue
            field = plate_px[ya:yb, xa:xb]
            v = values_c[ya:yb, xa:xb][field]
            v = v[~np.isnan(v)]
            if field.mean() >= 0.5 and len(v) >= 3:
                raw[j, i] = float(np.median(v))
    idx = ndimage.distance_transform_edt(np.isnan(raw), return_distances=False, return_indices=True)
    filled = raw[idx[0], idx[1]]
    grid = np.where(inside & np.isnan(raw), ndimage.uniform_filter(filled, 3), raw)
    grid[~inside] = np.nan

    def plate_thickness(p):
        i = int(round((p[0] - origin_point[0]) / GRID_M))
        j = int(round((p[1] - origin_point[1]) / GRID_M))
        i, j = min(max(i, 0), nx - 1), min(max(j, 0), ny - 1)
        v = grid[j, i]
        return RIM_THICKNESS if np.isnan(v) else float(v)

    def pitches(points_l, total):
        g = np.array(total, float)
        if np.isnan(g).any():
            k = np.arange(len(g))
            g[np.isnan(g)] = np.interp(k[np.isnan(g)], k[~np.isnan(g)], g[~np.isnan(g)])
        return [round_(max(0.0, gk - plate_thickness(p))) for p, gk in zip(points_l, g)]

    # Ribs from top (bass) to bottom (treble), width 25 → 21 mm (MAESSTRO Tab. 1)
    ribs.sort(key=lambda r: -np.mean([p[1] for p in r["punkte"]]))
    ribs_r = []
    for k, rp in enumerate(ribs):
        breadth = 0.025 - 0.004 * k / max(1, len(ribs) - 1)
        ribs_r.append({
            "name": f"rib {k + 1}",
            "material": "spruce",
            "line": [[round_(x), round_(y)] for x, y in rp["punkte"]],
            "height": pitches(rp["punkte"], rp["gesamt"]),
            "width": [round_(breadth)] * len(rp["punkte"]),
        })
    ribs_s = [{
        "name": "bridge",
        "material": "beech",
        "line": [[round_(x), round_(y)] for x, y in bridge],
        "height": pitches(bridge, bridge_total),
        "width": [0.032] * len(bridge),
    }]

    # Bridge points: C1 … B7 from appendix A, A0 … B0 and C8 extended along the bridge
    s = {k: position_on_line(points[k], bridge) for k in points}
    bass = np.mean([abs(s[k + 1] - s[k]) for k in (24, 25, 26)])
    treble = np.mean([abs(s[k] - s[k - 1]) for k in (105, 106, 107)])
    direction_bass = np.sign(s[24] - s[25])
    direction_treble = np.sign(s[107] - s[106])
    all_ = []
    for k in range(21, 109):
        if k in points:
            all_.append({"key": k, "x": points[k][0], "y": points[k][1], "source": "RT-0425 Appendix A"})
        else:
            target_path = s[24] + direction_bass * bass * (24 - k) if k < 24 else s[107] + direction_treble * treble * (k - 107)
            x, y = point_on_line(target_path, bridge)
            all_.append({"key": k, "x": round_(x, 3), "y": round_(y, 3), "source": "extended along the bridge"})

    # Listening points (BM6-1 a): a stereo pair 12 cm above the strings (like Salamander), above the
    # bridge points of the keys at the first and third quarter of the keyboard; z above the mid-plane
    # of the plate — the top of the bridge lies half a plate thickness plus the bridge height above it
    listening_points = []
    for name, share in (("left", 0.25), ("right", 0.75)):
        k = int(round(21 + share * (108 - 21)))
        p = next(q for q in all_ if q["key"] == k)
        place = (p["x"], p["y"])
        upper_side = plate_thickness(place) / 2.0 + value_on_line(place, ribs_s[0]["line"], ribs_s[0]["height"])
        listening_points.append({
            "name": name, "x": p["x"], "y": p["y"], "z": round_(upper_side + MICROPHONE_ABOVE_STRINGS),
            "source": f"BM6-1 a: 12 cm above the strings (Salamander README: \"~12cm above the strings\"), "
                      f"over the bridge point of key {k}",
        })

    grain = round(rib_angle + 90.0, 1)
    plan = {
        "format": "lumiviz-instrument-body-plan",
        "version": 11,
        "title": "Steinway D (RT-0425)",
        "description": "Soundboard of a Steinway D after Chabassier & Durufle, RT-0425 (2012): outline, plate "
                       "thickness, ribs and bridge read from Fig. 2, bridge points from Appendix A.",
        "source": "J. Chabassier, M. Durufle, Physical parameters for piano modeling, Inria RT-0425 (2012), "
                  "Fig. 2 (a, c, d), Sect. 2.1, Appendix A; spruce and beech after Chabassier, Joly & Chaigne, "
                  "JASA 134 (2013), Table I; widths of ribs and bridge after Elie, Cotte & Boutillon, Acta "
                  "Acustica 6 (2022), Table 1. Generated by make_steinway_d.py.",
        "units": "SI: m, kg/m^3, Pa",
        "materials": [
            {"name": "spruce", "kind": "orthotropic", "density": 380.0, "ex": 11.0e9, "ey": 0.65e9, "gxy": 0.66e9,
             "gxz": 1.2e9, "gyz": 0.042e9, "nuxy": 0.26, "lossFactor": 0.0,
             "source": "Chabassier, Joly & Chaigne 2013, Table I (spruce for the table and the ribs); RT-0425 Sect. 2.1, second row"},
            {"name": "beech", "kind": "orthotropic", "density": 750.0, "ex": 13.7e9, "ey": 2.24e9, "gxy": 1.61e9,
             "gxz": 1.06e9, "gyz": 0.46e9, "nuxy": 0.3, "lossFactor": 0.0,
             "source": "Chabassier, Joly & Chaigne 2013, Table I (beech for the bridge); RT-0425 Sect. 2.1"},
        ],
        "plate": {
            "material": "spruce",
            "grainAngle": grain,
            "outline": [[round_(x), round_(y)] for x, y in contour],
            "thickness": RIM_THICKNESS,
            "thicknessGrid": {
                "origin": [round_(origin_point[0]), round_(origin_point[1])],
                "step": GRID_M,
                "nx": nx,
                "ny": ny,
                "values": [None if np.isnan(v) else round_(float(v), 6) for v in grid.ravel()],
            },
            # Version 4 (S196, KQ7 a): holes in the plate — the soundboard of the grand piano has none
            "holes": [],
        },
        "ribs": ribs_r,
        "bridges": ribs_s,
        "bridgePoints": all_,
        "listeningPoints": listening_points,
        # Version 3 (S160): the back side (HU4 a, off — at the listening points 12 cm above the strings the
        # short circuit has no effect, finding HU4) and the damping law (HU4-1 a)
        "backside": {"rimDepth": 0.0, "shadowHz": 0.0,
                     "source": "off (HU4 a, S160): at listening points 12 cm above the strings the acoustic short "
                               "circuit does not act (near field); kept for far-field listening points"},
        "damping": {"a": 2.0e-5, "b": 0.07, "c": 4.5,
                    "source": "a and b after Chabassier & Durufle, RT-0425 (2012) Eq. 1, read as a polynomial in f "
                              "(finding S148); c = 4.5 1/s (HU4-1 a, S160) lifts the lowest modes to the loss factors "
                              "measured on soundboards, 1 to 3 % with a mean of 2.3 % (Ege, Boutillon & Rebillat 2013): "
                              "eta 3.0 % at 38 Hz, 2.3 % at 61 Hz, 1.5 % at 300 Hz to 1 kHz, 2.1 % at 3 kHz"},
        # Version 4 (S196, F-K1 a): the cavity behind the plate — the soundboard of the grand piano encloses none
        # Version 5 (S197, KQ17 a): `openings` — openings of the cavity outside the plate, none here
        "cavity": {"volume": 0.0, "endCorrection": 1.7, "q": 30.0,
                   "source": "none: a piano soundboard closes no cavity", "openings": [], "kind": "singlePressure", "tube": {"sections": [], "q": 30.0, "source": ""},
                   "openingModel": "endCorrection", "surroundings": "wall",
                   "innerLoss": {"openings": [], "points": [], "source": ""}},
        "rim": {"support": "clamped", "rotationalStiffness": 0.0, "source": "assumed: rim clamped (every plan up to version 5 was computed this way)", "sections": []},
        "barOverlap": "first",
        "pointSprings": [],
    }

    # Check: every bridge point on the bridge (half the width), report of the numbers
    point_distances = [distance_to_line((p["x"], p["y"]), bridge) for p in all_]
    print(f"Outline {len(contour)} points, area {area(contour):.3f} m²; grid {nx} x {ny} je {GRID_M} m")
    v = grid[~np.isnan(grid)]
    print(f"Plate {v.min() * 1e3:.2f} … {v.max() * 1e3:.2f} mm (Median {np.median(v) * 1e3:.2f})")
    hr = [h for l in ribs_r for h in l["height"]]
    print(f"Ribs {len(ribs_r)}, angle {rib_angle:.2f} degrees, height above the plate {min(hr) * 1e3:.1f} … {max(hr) * 1e3:.1f} mm; grain {grain} Grad")
    hs = ribs_s[0]["height"]
    print(f"Bridge {len(bridge)} points, length {sum(np.hypot(*(np.array(bridge[k + 1]) - bridge[k])) for k in range(len(bridge) - 1)):.3f} m, height {min(hs) * 1e3:.1f} … {max(hs) * 1e3:.1f} mm")
    print(f"Bridge points {len(all_)}: distance to the bridge line median {np.median(point_distances) * 1e3:.1f} mm, largest {max(point_distances) * 1e3:.1f} mm")
    for h in listening_points:
        print(f"Listening point {h['name']}: ({h['x']}, {h['y']}) m, z {h['z'] * 1e3:.1f} mm")
    if max(point_distances) > 0.016:
        raise SystemExit("A bridge point does not lie on the bridge (off by more than half the width).")

    if image_path:
        b = Image.fromarray(np.clip(d, 0, 255).astype(np.uint8)).convert("RGB")
        z = ImageDraw.Draw(b)
        z.line([m_to_px(*p) for p in contour] + [m_to_px(*contour[0])], fill=(0, 120, 255), width=1)
        z.line([m_to_px(*p) for p in bridge], fill=(0, 200, 0), width=1)
        for l in ribs_r:
            z.line([m_to_px(*p) for p in l["line"]], fill=(0, 0, 255), width=1)
        for p in all_:
            px, py = m_to_px(p["x"], p["y"])
            color = (255, 0, 255) if p["source"].startswith("RT") else (0, 160, 255)
            z.ellipse([px - 2, py - 2, px + 2, py + 2], outline=color)
        b.resize((b.width * 2, b.height * 2), Image.NEAREST).save(image_path)
    return plan


def area(contour):
    u = np.array(contour)
    return abs(np.dot(u[:, 0], np.roll(u[:, 1], -1)) - np.dot(u[:, 1], np.roll(u[:, 0], -1))) / 2


# --- Glass soundboards (S151, stage 31c-8, GB1 a, GL1 a, VA1 a) ------------------------------
# Soda-lime float glass, monolithic, isotropic: data sheets after EN 572 (cross-read with NGA FM05-12:
# 71.7 GPa, ν 0.22); η after Cremer/Heckl via Irvine 2010 Tab. 7 (span 0.6–2·10⁻³, the middle)
GLASS_DENSITY = 2500.0
GLASS_E = 70.0e9
GLASS_NU = 0.2
GLASS_ETA = 1.0e-3
GLASS_SOURCE = ("soda-lime float glass, monolithic: density, E and Poisson's ratio after European data sheets to "
               "EN 572 (NGA Glass Technical Paper FM05-12 (2023) gives 71.7 GPa and 0.22); loss factor 1e-3 after "
               "Cremer & Heckl via T. Irvine, Damping Properties of Materials (2010), Table 7, middle of 0.6-2e-3 "
               "(Ashby gives less). GL1 a.")


def thickness_in_grid(plate, p):
    """The plate thickness at p like `plate_thickness` in `build`: the nearest cell of the grid, outside
    it the value `thickness`."""
    r = plate["thicknessGrid"]
    i = min(max(int(round((p[0] - r["origin"][0]) / r["step"])), 0), r["nx"] - 1)
    j = min(max(int(round((p[1] - r["origin"][1]) / r["step"])), 0), r["ny"] - 1)
    v = r["values"][j * r["nx"] + i]
    return plate["thickness"] if v is None else v


def glass_soundboards(steinway):
    """Two imaginary instruments (GB1 a, GL1 a): the Steinway D with a plate of glass, ribs and bridge
    stay spruce and beech. `steinway_d_glass` with the thickness of the wooden soundboard (9 → 6 mm),
    `steinway_d_glass_same_mass` with the thickness profile times 380/2500 (same mass of the plate, 1.4 → 0.9 mm).
    The listening points keep x, y; z follows half the plate thickness. Breakage under the string load is not
    computed; in the damping, rim and radiation are missing (DM1 a)."""
    wood = next(m for m in steinway["materials"] if m["name"] == steinway["plate"]["material"])
    g = GLASS_E / (2.0 * (1.0 + GLASS_NU))
    glass = {"name": "glass", "kind": "isotropic", "density": GLASS_DENSITY, "ex": GLASS_E, "ey": GLASS_E, "gxy": g,
            "gxz": g, "gyz": g, "nuxy": GLASS_NU, "lossFactor": GLASS_ETA, "source": GLASS_SOURCE}
    plans = {}
    for name, factor, title, was in (
            ("steinway_d_glass", 1.0, "Steinway D with a glass soundboard",
             "the plate of soda-lime glass with the thickness of the wooden plate (6-10 mm)"),
            ("steinway_d_glass_same_mass", wood["density"] / GLASS_DENSITY, "Steinway D with a thin glass soundboard",
             "the plate of soda-lime glass with the mass of the wooden plate (thickness times 380/2500)")):
        plan = copy.deepcopy(steinway)
        plate = plan["plate"]
        plate["material"] = "glass"
        plate["thickness"] = round_(steinway["plate"]["thickness"] * factor, 6)
        plate["thicknessGrid"]["values"] = [None if v is None else round_(v * factor, 6)
                                             for v in steinway["plate"]["thicknessGrid"]["values"]]
        plan["materials"] = steinway["materials"] + [glass]
        for h, old in zip(plan["listeningPoints"], steinway["listeningPoints"]):
            place = (old["x"], old["y"])
            h["z"] = round_(old["z"] - thickness_in_grid(steinway["plate"], place) / 2.0 + thickness_in_grid(plate, place) / 2.0)
        plan["title"] = title
        plan["description"] = (f"Imagined instrument (GB1 a): the Steinway D of RT-0425 with {was}; ribs of spruce "
                               "and bridge of beech as in steinway_d. Fracture under the string load is not "
                               "computed; damping from the rim and from radiation is missing for the glass.")
        plan["source"] = ("steinway_d.lvinstbodyplan (make_steinway_d.py) with a glass plate after GL1 a; "
                          + GLASS_SOURCE.split(":", 1)[0] + ", values see material 'glass'. Generated by make_steinway_d.py.")
        plans[name] = plan
    return plans


def check_glass_soundboards(steinway, plans):
    """Report: thickness and mass of the plate per glass soundboard against the wooden soundboard."""
    def plate(plan):
        p = plan["plate"]
        density = {m["name"]: m["density"] for m in plan["materials"]}[p["material"]]
        r = p["thicknessGrid"]
        value_list = [v for v in r["values"] if v is not None]
        return min(value_list), max(value_list), sum(value_list) * r["step"] ** 2 * density
    for name, plan in [("steinway_d", steinway)] + list(plans.items()):
        d0, d1, m = plate(plan)
        z = ", ".join("%.1f" % (h["z"] * 1e3) for h in plan["listeningPoints"])
        print(f"{name}: plate {d0 * 1e3:.2f} … {d1 * 1e3:.2f} mm, mass of the plate (grid) {m:.2f} kg, "
              f"listening points z {z} mm")


# --- MAESSTRO touchstone (S150, PF1 a, PF2 a) ---------------------------------------------
MAESSTRO_PLATE = 0.008                  # Tab. 1: Panel 8 mm
MAESSTRO_BRIDGE_BASS = 0.060               # Tab. 1: Bridge #1 (bass) 60 mm
MAESSTRO_BRIDGE_TREBLE = 0.020            # Tab. 1: Bridge #2 (treble) 20 mm
MAESSTRO_BRIDGE_WIDTH = 0.032             # Tab. 1: both 32 mm
MAESSTRO_RIB_HEIGHT = (0.027, 0.017)    # Tab. 1: 27 (bass rib) to 17 mm (treble rib)
MAESSTRO_RIB_WIDTH = (0.025, 0.021)   # Tab. 1: 25 (bass rib) to 21 mm (treble rib)
MAESSTRO_GRAIN = 135.0                   # Tab. 1
MAESSTRO_ETA = 0.02                      # Tab. 2: 2 % per material
LAST_BASS_KEY = 40                   # PF2 a: the bass arm carries 21–40 (appendix A, Fig. 6)
# Fig. 4 (a), list of ribs: "Rib15", ends in mm (of the spot check after PF1 a)
MAESSTRO_RIB15 = ((0.147, 1.694), (0.336, 1.850))
# PF3 a (S150): MAESSTRO has 17 ribs, RT-0425 16 — the seventeenth lies in the treble corner, in the
# image 23 px (about 105 mm) behind the sixteenth (`--bild` measures the distances); parallel to
# our last rib, set back from the outline as far as that one
MAESSTRO_CORNER_RIB_DISTANCE = 0.105


def intersection_with_outline(a, direction, contour):
    """The parameters t at which the straight line a + t·direction intersects the outline, ascending."""
    ts = []
    n = len(contour)
    for k in range(n):
        p, q = np.array(contour[k]), np.array(contour[(k + 1) % n])
        m = np.column_stack([direction, p - q])
        if abs(np.linalg.det(m)) < 1e-12:
            continue
        t, u = np.linalg.solve(m, p - a)
        if 0.0 <= u <= 1.0:
            ts.append(float(t))
    return sorted(ts)


def corner_rib(ribs, contour, treble_bridge):
    """The seventeenth rib (PF3 a): parallel to the last one, further away from the second to last by
    MAESSTRO_CORNER_RIB_DISTANCE; the piece within the outline that crosses the treble bridge, set back at both
    ends as far as the last rib is from the rim on average."""
    last, second_to_last = np.array(ribs[-1], float), np.array(ribs[-2], float)
    direction = (last[-1] - last[0]) / np.hypot(*(last[-1] - last[0]))
    transverse = np.array([-direction[1], direction[0]])
    if np.dot(np.mean(last, axis=0) - np.mean(second_to_last, axis=0), transverse) < 0:
        transverse = -transverse
    a = last[0] + MAESSTRO_CORNER_RIB_DISTANCE * transverse
    ts = intersection_with_outline(a, direction, contour)
    bridge = [tuple(p) for p in treble_bridge]
    pieces = [(ts[i], ts[i + 1]) for i in range(0, len(ts) - 1, 2)]
    t0, t1 = min(pieces, key=lambda s: distance_to_line(tuple(a + 0.5 * (s[0] + s[1]) * direction), bridge))
    # how far before the outline the last rib ends along its line
    tl = intersection_with_outline(last[0], direction, contour)
    end = float(np.dot(last[-1] - last[0], direction))
    cleaned = max(t for t in tl if t <= 1e-9)
    output_json = min(t for t in tl if t >= end - 1e-9)
    back = 0.5 * ((0.0 - cleaned) + (output_json - end))
    return [tuple(a + t * direction) for t in np.linspace(t0 + back, t1 - back, 9)]


def point_extended(s, line_shape):
    """The point at arc length s; before the start and behind the end straight on."""
    length = position_on_line(line_shape[-1], line_shape)
    if s < 0.0:
        a, b = np.array(line_shape[0]), np.array(line_shape[1])
        return tuple(a + (b - a) / np.hypot(*(b - a)) * s)
    if s > length:
        a, b = np.array(line_shape[-2]), np.array(line_shape[-1])
        return tuple(b + (b - a) / np.hypot(*(b - a)) * (s - length))
    return point_on_line(s, line_shape)


def partial_line(line_shape, sa, sb):
    """The piece of the line between the arc lengths sa < sb, with the end points (also beyond the line)."""
    piece = [point_extended(sa, line_shape)]
    if sa < 0.0 < sb:
        piece.append(tuple(line_shape[0]))
    s = 0.0
    for k in range(1, len(line_shape)):
        s += float(np.hypot(*(np.array(line_shape[k]) - np.array(line_shape[k - 1]))))
        if sa < s < sb:
            piece.append(tuple(line_shape[k]))
    piece.append(point_extended(sb, line_shape))
    return piece


def maesstro(steinway):
    """The touchstone of MAESSTRO (Elie, Cotte & Boutillon 2022, "RP"): outline, rib lines and
    bridge points as in the Steinway D from RT-0425, on top of that the simplifications from the text and Tab. 1–2.

    The bridge is split (PF2 a): RT-0425 draws it continuously with a hook, MAESSTRO
    Fig. 4 and 6 show two bridges. The bass bridge carries the keys 21–40 (the bass arm, on which
    appendix A has them; Fig. 6 jumps between index 17 and 18 = MIDI 40 and 41, index 1 = C1), the
    treble bridge 41–108. Each ends one key distance behind its outermost key; the hook
    in between is dropped."""
    line_shape = [tuple(p) for p in steinway["bridges"][0]["line"]]
    points = {p["key"]: (p["x"], p["y"]) for p in steinway["bridgePoints"]}
    s = {k: position_on_line(p, line_shape) for k, p in points.items()}
    bass = [k for k in points if k <= LAST_BASS_KEY]
    treble = [k for k in points if k > LAST_BASS_KEY]
    # the bass bridge runs from key 40 (start of the line) to A0, the treble bridge from F2 to C8; each of the
    # four ends one key distance behind the outermost key (PF2 a), beyond the line where necessary
    def step(k, neighbor):
        return abs(s[k] - s[neighbor])

    high, low = max(bass), min(bass)  # 40 and 21
    bass_start = s[high] - step(high, high - 1)
    bass_end = s[low] + step(low, low + 1)
    first, last = min(treble), max(treble)  # 41 and 108
    treble_start = s[first] - step(first, first + 1)
    treble_end = s[last] + step(last, last - 1)
    if not (max(s[k] for k in bass) < bass_end < treble_start < min(s[k] for k in treble)):
        raise SystemExit("Bridge: bass and treble parts do not lie separately on the line.")
    bridge_bass = partial_line(line_shape, bass_start, bass_end)
    bridge_treble = partial_line(line_shape, treble_start, treble_end)
    um = steinway["plate"]["outline"]
    for p in (bridge_bass[0], bridge_bass[-1], bridge_treble[0], bridge_treble[-1]):
        if not inner(um, p):
            raise SystemExit(f"Bridge: the end {p} lies outside the outline.")

    def rib(name, material, points_l, rise, breadth):
        return {"name": name, "material": material, "line": [[round_(x), round_(y)] for x, y in points_l],
                "height": [round_(rise)] * len(points_l), "width": [round_(breadth)] * len(points_l)}

    bridges = [rib("bass bridge", "beech", bridge_bass, MAESSTRO_BRIDGE_BASS, MAESSTRO_BRIDGE_WIDTH),
             rib("treble bridge", "beech", bridge_treble, MAESSTRO_BRIDGE_TREBLE, MAESSTRO_BRIDGE_WIDTH)]
    # the 16 ribs of RT-0425 (sorted from bass to treble) and the seventeenth in the treble corner
    # (PF3 a); height and width after Tab. 1 from the bass rib to the treble rib across all 17
    lines = [(r["name"], [tuple(p) for p in r["line"]]) for r in steinway["ribs"]]
    lines.append((f"rib {len(lines) + 1}",
                   corner_rib([l for _, l in lines], steinway["plate"]["outline"], bridge_treble)))
    ribs = []
    n = len(lines)
    for k, (name, line_r) in enumerate(lines):
        t = k / max(1, n - 1)
        rise = MAESSTRO_RIB_HEIGHT[0] + t * (MAESSTRO_RIB_HEIGHT[1] - MAESSTRO_RIB_HEIGHT[0])
        breadth = MAESSTRO_RIB_WIDTH[0] + t * (MAESSTRO_RIB_WIDTH[1] - MAESSTRO_RIB_WIDTH[0])
        ribs.append(rib(name, "sitka", line_r, rise, breadth))

    # Listening points at the same places, z with the bridge height of the bridge on which the key lies
    listening_points = []
    for h in steinway["listeningPoints"]:
        place = (h["x"], h["y"])
        bridge = min(bridges, key=lambda l: distance_to_line(place, [tuple(p) for p in l["line"]]))
        z = MAESSTRO_PLATE / 2.0 + bridge["height"][0] + MICROPHONE_ABOVE_STRINGS
        listening_points.append(dict(h, z=round_(z)))

    tab2 = "Elie, Cotte & Boutillon, Acta Acustica 6 (2022), Table 2"
    return {
        "format": steinway["format"],
        "version": steinway["version"],
        "title": "MAESSTRO reference piano (RP)",
        "description": "Test case after Elie, Cotte & Boutillon (2022): the Steinway D of RT-0425 with the "
                       "simplifications of MAESSTRO - constant plate thickness, two bridges of constant "
                       "height, ribs without taper, Sitka spruce and beech with a loss factor of 2 %. "
                       "Test data, not shipped.",
        "source": "Outline, rib lines and bridge points as steinway_d.lvinstbodyplan (RT-0425); plate, bridges, "
                  "ribs and grain after Elie, Cotte & Boutillon, Acta Acustica 6 (2022) 30, Sect. 3.1 and "
                  "Table 1; materials after Table 2; the bridge split between keys 40 and 41 after RT-0425 "
                  "Appendix A and Fig. 6 (note index 1 = C1). Generated by make_steinway_d.py --maesstro.",
        "units": steinway["units"],
        "materials": [
            {"name": "sitka", "kind": "orthotropic", "density": 380.0, "ex": 11.0e9, "ey": 0.65e9, "gxy": 0.66e9,
             "gxz": 1.2e9, "gyz": 0.042e9, "nuxy": 0.26, "lossFactor": MAESSTRO_ETA,
             "source": f"{tab2} (Sitka spruce)"},
            {"name": "beech", "kind": "orthotropic", "density": 750.0, "ex": 13.7e9, "ey": 2.24e9, "gxy": 1.61e9,
             "gxz": 1.06e9, "gyz": 0.46e9, "nuxy": 0.3, "lossFactor": MAESSTRO_ETA,
             "source": f"{tab2} (Beech)"},
        ],
        "plate": {
            "material": "sitka",
            "grainAngle": MAESSTRO_GRAIN,
            "outline": steinway["plate"]["outline"],
            "thickness": MAESSTRO_PLATE,
            "thicknessGrid": {"origin": [0.0, 0.0], "step": 0.0, "nx": 0, "ny": 0, "values": []},
        },
        "ribs": ribs,
        "bridges": bridges,
        "bridgePoints": steinway["bridgePoints"],
        "listeningPoints": listening_points,
    }


def check_maesstro(plan):
    """Report of the numbers that PF1 a checks against Fig. 4 (a); aborts if a bridge point does not
    lie on its bridge."""
    bass, treble = ([tuple(p) for p in l["line"]] for l in plan["bridges"])
    largest = 0.0
    for p in plan["bridgePoints"]:
        bridge = bass if p["key"] <= LAST_BASS_KEY else treble
        largest = max(largest, distance_to_line((p["x"], p["y"]), bridge))
    for name, l in (("Bass-Steg", bass), ("Diskant-Steg", treble)):
        length = sum(np.hypot(*(np.array(l[k + 1]) - l[k])) for k in range(len(l) - 1))
        print(f"{name}: {len(l)} points, length {length:.3f} m, from ({l[0][0]:.3f}, {l[0][1]:.3f}) "
              f"to ({l[-1][0]:.3f}, {l[-1][1]:.3f})")
    print(f"Bridge points on their bridge: largest distance {largest * 1e3:.1f} mm")
    if largest > MAESSTRO_BRIDGE_WIDTH / 2:
        raise SystemExit("A bridge point does not lie on its bridge (off by more than half the width).")
    angle_value = []
    for r in plan["ribs"]:
        a, b = r["line"][0], r["line"][-1]
        angle_value.append(np.degrees(np.arctan2(b[1] - a[1], b[0] - a[0])))
    distances = []
    for r0, r1 in zip(plan["ribs"], plan["ribs"][1:]):
        center = np.mean(np.array(r1["line"]), axis=0)
        distances.append(distance_to_line(tuple(center), [tuple(p) for p in r0["line"]]))
    print(f"Ribs {len(plan['ribs'])}, angle {min(angle_value):.1f} … {max(angle_value):.1f} Grad, "
          f"distance {min(distances) * 1e3:.0f} … {max(distances) * 1e3:.0f} mm, "
          f"height {plan['ribs'][0]['height'][0] * 1e3:.0f} … {plan['ribs'][-1]['height'][0] * 1e3:.0f} mm")
    a, b = MAESSTRO_RIB15
    w15 = np.degrees(np.arctan2(b[1] - a[1], b[0] - a[0]))
    next_ = min(plan["ribs"], key=lambda r: distance_to_line(a, [tuple(p) for p in r["line"]])
                   + distance_to_line(b, [tuple(p) for p in r["line"]]))
    present = distance_to_line(a, [tuple(p) for p in next_["line"]])
    db = distance_to_line(b, [tuple(p) for p in next_["line"]])
    print(f"Spot check Rib15 from Fig. 4 (a): angle {w15:.1f} degrees; nearest rib {next_['name']}, "
          f"ends off by {present * 1e3:.0f} and {db * 1e3:.0f} mm")


def variants(rp):
    """The three modified grand pianos from MAESSTRO §3.2 (S151, VA1 a), each "similar to the reference piano
    RP except …": MP1 the plate twice as thick (16 mm), MP2 "inter-rib spacing twice as RP (see
    Fig. 4b)" — Fig. 4 (b) shows 9 ribs, the bass rib and every second one after it up to the corner rib,
    each with its dimensions from RP —, MP3 "without ribs: all ribs have been removed and the bridges are
    the only superstructures". The listening points keep x, y; z follows the plate thickness."""
    sec = "Elie, Cotte & Boutillon, Acta Acustica 6 (2022) 30, Sect. 3.2"
    mp1 = copy.deepcopy(rp)
    mp1["plate"]["thickness"] = 2 * MAESSTRO_PLATE
    for h in mp1["listeningPoints"]:
        h["z"] = round_(h["z"] + MAESSTRO_PLATE / 2.0)
    mp2 = copy.deepcopy(rp)
    mp2["ribs"] = rp["ribs"][::2]
    mp3 = copy.deepcopy(rp)
    mp3["ribs"] = []
    plans = {}
    for name, plan, title, was in (
            ("maesstro_mp1", mp1, "MAESSTRO modified piano 1 (MP1)",
             "the soundboard twice as thick, 16 mm (\"the thickness of the soundboard is twice the one of RP\")"),
            ("maesstro_mp2", mp2, "MAESSTRO modified piano 2 (MP2)",
             "inter-rib spacing twice as RP: ribs 1, 3, ..., 17 of RP with their own sizes (9 ribs, as Fig. 4b)"),
            ("maesstro_mp3", mp3, "MAESSTRO modified piano 3 (MP3)",
             "without ribs (\"all ribs have been removed and the bridges are the only superstructures\")")):
        plan["title"] = title
        plan["description"] = (f"Variant of the MAESSTRO test case RP after Elie, Cotte & Boutillon (2022): {was}. "
                               "Test data, not shipped.")
        plan["source"] = (f"maesstro_rp.lvinstbodyplan (make_steinway_d.py --maesstro) with the modification of {sec}"
                          + (" and Fig. 4b." if name == "maesstro_mp2" else ".") + " Generated by make_steinway_d.py --maesstro.")
        plans[name] = plan
    return plans


def check_variants(rp, plans):
    """Report: mass and ribs per variant against RP (mass over area and ribs, like `mass`)."""
    def mass(plan):
        density = {m["name"]: m["density"] for m in plan["materials"]}
        m = area(plan["plate"]["outline"]) * plan["plate"]["thickness"] * density[plan["plate"]["material"]]
        for l in plan["ribs"] + plan["bridges"]:
            for k in range(len(l["line"]) - 1):
                length = float(np.hypot(*(np.array(l["line"][k + 1]) - np.array(l["line"][k]))))
                h = (l["height"][k] + l["height"][k + 1]) / 2
                b = (l["width"][k] + l["width"][k + 1]) / 2
                m += length * h * b * density[l["material"]]
        return m
    print(f"RP: plate {rp['plate']['thickness'] * 1e3:.0f} mm, ribs {len(rp['ribs'])}, mass {mass(rp):.2f} kg")
    for name, plan in plans.items():
        ribs = ", ".join(r["name"].split()[-1] for r in plan["ribs"]) or "-"
        z = ", ".join("%.1f" % (h["z"] * 1e3) for h in plan["listeningPoints"])
        print(f"{name}: plate {plan['plate']['thickness'] * 1e3:.0f} mm, ribs {len(plan['ribs'])} ({ribs}), "
              f"mass {mass(plan):.2f} kg, listening points z {z} mm")


def maesstro_image(plan, maesstro_pdf, image_path, columns=(222, 610)):
    """Lays the touchstone over Fig. 4 (a) — with `columns=(650, 1094)` a variant over Fig. 4 (b): the
    outline (blue in the screenshot) determines scale and offset (one scale for both axes,
    fitted through the distance of the rim points)."""
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["pdfimages", "-f", "6", "-l", "6", "-png", maesstro_pdf, str(Path(tmp) / "a")], check=True)
        filled = np.asarray(Image.open(Path(tmp) / "a-000.png").convert("RGB")).astype(int)
    a = filled[:, columns[0]:columns[1]]  # (a) to the right of the control bar, (b) the right half
    r, g, b = a[:, :, 0], a[:, :, 1], a[:, :, 2]
    blue = (b > 215) & (b - r > 30)  # the outline is pale, about (195, 220, 245)
    blue[:60, :] = False  # Header of the window
    blue[:, :25] = False  # Edge of the control bar; the line breaks into pieces in the JPEG — all count
    field = ndimage.distance_transform_edt(~blue)
    um = np.array(plan["plate"]["outline"] + [plan["plate"]["outline"][0]], float)
    density = []
    for k in range(len(um) - 1):
        for t in np.linspace(0, 1, 12, endpoint=False):
            density.append(um[k] + t * (um[k + 1] - um[k]))
    rim = np.array(density)
    ys, xs = np.nonzero(blue)
    start = [(xs.max() - xs.min()) / np.ptp(rim[:, 0]), xs.min() - rim[:, 0].min() * (xs.max() - xs.min()) / np.ptp(rim[:, 0]),
             ys.max() + rim[:, 1].min() * (xs.max() - xs.min()) / np.ptp(rim[:, 0])]

    def placement(t, p):
        p = np.asarray(p, float)
        return t[0] * p[..., 0] + t[1], -t[0] * p[..., 1] + t[2]

    in_image = np.column_stack([xs, ys])[::3].astype(float)

    def cost(t):
        # in both directions: our outline to the rim in the image and the rim in the image to our outline
        px, py = placement(t, rim)
        if not ((px >= 0) & (px < a.shape[1] - 1) & (py >= 0) & (py < a.shape[0] - 1)).all():
            return 1e9
        forward = float(ndimage.map_coordinates(field, [py, px], order=1).mean())
        back = float(spatial.cKDTree(np.column_stack([px, py])).query(in_image)[0].mean())
        return forward + back

    t = optimize.minimize(cost, start, method="Nelder-Mead", options={"xatol": 1e-3, "fatol": 1e-4, "maxiter": 4000}).x
    px, py = placement(t, rim)
    d = ndimage.map_coordinates(field, [py, px], order=1)
    part = "(a)" if columns[0] < 600 else "(b)"
    print(f"Abb. 4 {part} placed: {1e3 / t[0]:.1f} mm per pixel; outline to the edge in the image median {np.median(d):.1f} px, "
          f"largest {d.max():.1f} px")

    # the ribs of MAESSTRO (green): direction from the sharpest clustering, distance of the peaks
    green = (g - r > 12) & (g - b > 12) & (g < 230)
    green[:60, :] = False
    gy, gx = np.nonzero(green)
    best = None
    for degree in np.arange(-55.0, -25.0, 0.1):
        w = np.radians(degree)
        transverse = -gx * np.sin(w) + gy * np.cos(w)
        h, _ = np.histogram(transverse, bins=np.arange(transverse.min(), transverse.max() + 2, 1.5))
        sharpness = float((h.astype(float) ** 2).sum())
        if best is None or sharpness > best[0]:
            best = (sharpness, degree)
    w = np.radians(best[1])
    transverse = -gx * np.sin(w) + gy * np.cos(w)
    h, edges = np.histogram(transverse, bins=np.arange(transverse.min() - 1, transverse.max() + 3, 1.0))
    smooth = ndimage.uniform_filter1d(h.astype(float), 3)
    peaks = []
    for k in range(2, len(smooth) - 2):
        if smooth[k] == smooth[k - 2:k + 3].max() and smooth[k] > 0.1 * smooth.max():  # the short ones in the treble
            if peaks and k - peaks[-1] < 6:
                if smooth[k] > smooth[peaks[-1]]:
                    peaks[-1] = k
            else:
                peaks.append(k)
    placements = [(edges[k] + edges[k + 1]) / 2 for k in peaks]
    point_distances = [d_px * 1e3 / t[0] for d_px in np.diff(placements)]
    print(f"Ribs in Fig. 4 {part} (green, in (a) with the selected Rib15): {len(placements)}, angle {-best[1]:.1f} Grad, "
          f"distance {min(point_distances):.0f} … {max(point_distances):.0f} mm")

    # the bridges of MAESSTRO (pink) against ours: distance of every pink pixel to the nearest bridge
    rosa = (r - g > 15) & (b - g > 10)  # about (249, 220, 242); the pale outline has r < g
    rosa[:60, :] = False
    ry, rx = np.nonzero(rosa)
    ours = []
    for bridge in plan["bridges"]:
        l = np.array(bridge["line"], float)
        for k in range(len(l) - 1):
            for u in np.linspace(0, 1, 20, endpoint=False):
                ours.append(l[k] + u * (l[k + 1] - l[k]))
    ux, uy = placement(t, np.array(ours))
    dr = spatial.cKDTree(np.column_stack([ux, uy])).query(np.column_stack([rx, ry]))[0] * 1e3 / t[0]
    print(f"Bridges: pink to ours median {np.median(dr):.0f} mm, 90 % below {np.percentile(dr, 90):.0f} mm "
          f"(the placement in the image is only fitted via the outline)")
    image = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).convert("RGB")
    z = ImageDraw.Draw(image)

    def tension(points_l, color, breadth=1):
        z.line([tuple(np.array(placement(t, p)).tolist()) for p in points_l], fill=color, width=breadth)

    tension(plan["plate"]["outline"] + [plan["plate"]["outline"][0]], (255, 140, 0))
    for r in plan["ribs"]:
        tension(r["line"], (0, 0, 0))
    for bridge, color in zip(plan["bridges"], ((200, 0, 0), (120, 0, 160))):
        tension(bridge["line"], color, 2)
    if part == "(a)":
        tension(MAESSTRO_RIB15, (0, 180, 255), 2)
    image.resize((image.width * 3, image.height * 3), Image.LANCZOS).save(image_path)


def main(argv):
    if not argv or argv[0].startswith("--"):
        raise SystemExit(__doc__)
    pdf = argv[0]
    target_path = None
    image = None
    maesstro_pdf = None
    k = 1
    while k < len(argv):
        if argv[k] == "--ziel":
            target_path = Path(argv[k + 1])
            k += 2
        elif argv[k] == "--bild":
            image = argv[k + 1]
            k += 2
        elif argv[k] == "--maesstro":
            maesstro_pdf = argv[k + 1]
            k += 2
        else:
            raise SystemExit(f"unknown: {argv[k]}")
    if maesstro_pdf:
        plan = maesstro(build(pdf))
        check_maesstro(plan)
        plans = {"maesstro_rp": plan}
        plans.update(variants(plan))
        check_variants(plan, {k: v for k, v in plans.items() if k != "maesstro_rp"})
        if image:
            maesstro_image(plan, maesstro_pdf, image)
            natural_note = Path(image)
            print("MP2 on Fig. 4 (b):")
            maesstro_image(plans["maesstro_mp2"], maesstro_pdf, str(natural_note.with_name(natural_note.stem + "_mp2" + natural_note.suffix)),
                          columns=(650, 1094))
        target_path = target_path or Path(__file__).resolve().parents[3] / "projects/apps/LumiViz/tests/common/TestSupport/koerper"
    else:
        steinway = build(pdf, image)
        plans = {"steinway_d": steinway}
        plans.update(glass_soundboards(steinway))
        check_glass_soundboards(steinway, {k: v for k, v in plans.items() if k != "steinway_d"})
        target_path = target_path or Path(__file__).resolve().parent
    target_path.mkdir(parents=True, exist_ok=True)
    for name, plan in plans.items():
        file = target_path / (name + ".lvinstbodyplan")
        file.write_text(json.dumps(plan, indent=4, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
        print(f"written: {file}")


if __name__ == "__main__":
    main(sys.argv[1:])
