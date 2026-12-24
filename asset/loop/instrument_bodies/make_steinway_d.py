"""Erzeugt den Bauplan des Resonanzbodens eines Steinway D aus RT-0425 (S147, Stufe 31c-1;
Entscheide Patrik BM1 a, BM2 a, BM3 a, GB1 a).

    python -I asset/loop/instrument_bodies/make_steinway_d.py <RT-0425.pdf> [--ziel <ordner>] [--bild <datei.png>]
    python -I asset/loop/instrument_bodies/make_steinway_d.py <RT-0425.pdf> --maesstro <MAESSTRO.pdf> [--ziel <ordner>] [--bild <datei.png>]

Mit `--maesstro` (S150, PF1 a, PF2 a) entsteht statt des Steinway der Pruefstein von MAESSTRO
(Elie, Cotte & Boutillon, Acta Acustica 6 (2022) 30, „RP"): `maesstro_rp.lvinstbodyplan`, von
sich aus unter den Testdaten `projects/apps/LumiViz/tests/common/TestSupport/koerper/` (nicht
mitgeliefert). Umriss, Rippenlinien und Stegpunkte wie im Steinway; Platte 8 mm, zwei Stege
(Bass 60 mm fuer die Tasten 21–40, Diskant 20 mm fuer 41–108, je 32 mm breit; der Haken von
RT-0425 entfaellt), Rippen ohne Verjuengung 27 → 17 mm hoch und 25 → 21 mm breit, Faser 135
Grad, Sitka und Buche aus Tab. 2 mit η = 2 %. `--bild` legt den Pruefstein dann auf Abb. 4 (a)
(Umriss orange, Rippen schwarz, Bass-Steg rot, Diskant-Steg lila, Rib15 aus der Liste der
Oberflaeche hellblau) und misst Zahl, Winkel und Abstand der Rippen von MAESSTRO im Bild.
Derselbe Lauf schreibt die drei Varianten aus MAESSTRO §3.2 (S151, Stufe 31c-8, VA1 a) daneben:
`maesstro_mp1` (Platte 16 mm), `maesstro_mp2` (doppelter Rippenabstand — jede zweite Rippe ab
der Bass-Rippe, 9 von 17 wie Abb. 4 b), `maesstro_mp3` (ohne Rippen); mit `--bild` liegt MP2
zusaetzlich auf Abb. 4 (b) (`<bild>_mp2.png`).

Quelle: J. Chabassier, M. Duruflé, „Physical parameters for piano modeling", Inria RT-0425
(2012), hal-00688679 — die PDF liegt nur lokal unter
`projects/apps/LumiViz/docs/modellierung/hammer-saite/quellen/` (nicht im Repo). Gebraucht
werden `pdftotext` und `pdfimages` (Poppler), dazu numpy, scipy, Pillow.

Schreibt `steinway_d.lvinstbodyplan` (Format `lumiviz-instrument-body-plan`, Fassung 2) neben
dieses Skript oder nach `--ziel`, dazu die zwei Glasboeden aus dem Steinway (S151, Stufe 31c-8,
GB1 a, GL1 a): `steinway_d_glass` (Dicke wie Holz) und `steinway_d_glass_same_mass` (gleiche Masse
der Platte). Kein Zufall: zwei Laeufe ergeben dieselbe Datei.
**Massgebend ist die Datei im Repo, nicht ein neuer Lauf** — zuerst mit `--ziel` in eine Kopie
schreiben und vergleichen.

Was woher kommt:

- **Umriss:** Abb. 2 (a), die einzige Ansicht ohne Achsen — (c) und (d) schneiden den Boden an
  den Achsen ab (unten rechts liegt B7 bei y = -0,03 m). (a) wird so gelegt, dass die
  Stegpunkte aus Anhang A auf ihrem Steg (magenta) liegen und der Rand von (c), wo er nicht
  abgeschnitten ist, auf ihrem Rand (zwei Stuetzen; Massstab und Versatz je Achse).
- **Achsen von (c) und (d):** 290 px/m in beiden Richtungen; x = 0,2 m beim Teilstrich 276,5 px,
  y = 0 bei 617,5 px (Teilstriche rechts alle 58 px = 0,2 m). Ein Pixel rund 3,4 mm.
- **Dicke der Platte:** Abb. 2 (c), Farbe gegen die Farbskala des Bildes (6–10 mm; die
  Bildunterschrift sagt „AU", die Skala traegt Zahlen), je Zelle von 2 cm der Median; Zellen
  unter Rippen und Steg aus den Nachbarn, Zellen ausserhalb von (c) vom naechsten Wert.
  §2.1 nennt „between 6 mm and 9 mm"; das Bild zeigt in der Mitte bis 9,9 mm.
- **Rippen und Steg:** Abb. 2 (d), Farbe gegen ihre Skala (0,01–0,09 m) = Dicke **gesamt**
  (Platte und Leiste, so rechnet RT-0425); die Hoehe der Leiste ist gesamt minus Platte an
  derselben Stelle. Rippen: Richtung aus der schaerfsten Haeufung, je Rippe das laengste
  Stueck (der Steg kreuzt), neun Stuetzpunkte. Steg: ein Zug vom Ende des Bass-Arms ueber den
  Haken bis ins Diskant; wo (d) ihn abschneidet, aus (a) verlaengert (Hoehe dort wie der
  letzte Wert). Ausreisser (Kreuzungen) per gleitendem Median.
- **Breiten:** RT-0425 nennt keine. Rippen 25 mm (Bass) bis 21 mm (Diskant), Steg 32 mm —
  MAESSTRO Tab. 1 (Elie, Cotté & Boutillon 2022), BM2 a.
- **Holz:** Chabassier, Joly & Chaigne 2013 (JASA) Tab. I, „Spruce for the table and the
  ribs, Beech for the bridge" — die zweite Fichtenzeile von RT-0425 §2.1. Verlustfaktor 0 =
  keine Angabe (die modale Daempfung nach RT-0425 Gl. 1 legt 31c-5 fest).
- **Faser:** quer zu den Rippen (Annahme: im Klavierbau laufen Rippen quer zur Faser);
  MAESSTRO setzt fuer seinen vereinfachten Steinway D 135 Grad.
- **Stegpunkte:** RT-0425 Anhang A (x0, y0) fuer C1 … B7 (Anhang B traegt dieselben Werte).
  A0, A#0, B0 und C8 fehlen dort: entlang des Stegs verlaengert, im Abstand der drei
  naechsten Noten, Quelle „extended along the bridge".
- **Hoerorte** (S148, BM6 a, BM6-1 a): ein Stereopaar `left`/`right` 12 cm ueber den Saiten
  (die Readme von *Salamander*: „~12cm above the strings"), ueber den Stegpunkten der Tasten
  am ersten und dritten Viertel der Tastatur (MIDI 43 und 86). z ueber der Mittelflaeche der
  Platte: halbe Plattendicke plus Hoehe des Stegs dort plus 12 cm.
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

# --- Eichung von Abb. 2 (c) und (d) ---------------------------------------------------
PX_JE_M = 290.0
X_REFERENCE_PX, X_REFERENCE_M = 276.5, 0.2
Y_NULL_PX = 617.5
FRAME_FIELDS = (233, 55, 623, 621)  # x0, y0, x1, y1 innen
SCALE_X = 676
GRID_M = 0.02
RIM_THICKNESS = 0.006  # §2.1: am Rand 6 mm
MICROPHONE_ABOVE_STRINGS = 0.12  # Salamander: „~12cm above the strings" (BM6-1 a)

NOTES = {"C": 0, "Cd": 1, "D": 2, "Dd": 3, "E": 4, "F": 5, "Fd": 6, "G": 7, "Ab": 8, "A": 9, "Ad": 10, "B": 11}


def piano_key(name):
    m = re.match(r"^([A-G](?:d|b)?)(\d)$", name)
    return 12 * (int(m.group(2)) + 1) + NOTES[m.group(1)]


# --- Stegpunkte aus Anhang A ------------------------------------------------------------
def bridge_points(pdf):
    count = re.compile(r"^-?\d\.\d\d$")
    note = re.compile(r"^[A-G](?:d|b)?\d$")
    points = {}
    for side_name in range(11, 19):  # Anhang A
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


# --- Bilder -----------------------------------------------------------------------------
def images(pdf, folder):
    subprocess.run(["pdfimages", "-f", "9", "-l", "9", "-png", pdf, str(Path(folder) / "b")], check=True)

    def load(top, bottom):
        a = np.asarray(Image.open(Path(folder) / top).convert("RGB")).astype(int)
        b = np.asarray(Image.open(Path(folder) / bottom).convert("RGB")).astype(int)
        return np.vstack([a, b])

    a = np.asarray(Image.open(Path(folder) / "b-000.png").convert("RGB")).astype(int)
    return a, load("b-002.png", "b-003.png"), load("b-004.png", "b-005.png")


def px_zu_m(px, py):
    return X_REFERENCE_M + (px - X_REFERENCE_PX) / PX_JE_M, (Y_NULL_PX - py) / PX_JE_M


def m_zu_px(x, y):
    return X_REFERENCE_PX + (x - X_REFERENCE_M) * PX_JE_M, Y_NULL_PX - y * PX_JE_M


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
    ab = b - a
    n = np.hypot(*ab)
    point_distances = [abs(ab[0] * (p[1] - a[1]) - ab[1] * (p[0] - a[0])) / n if n > 0 else np.hypot(p[0] - a[0], p[1] - a[1])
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


# --- Platte aus (c) ---------------------------------------------------------------------
def plate_from_c(c):
    white = (c > 245).all(axis=2)
    frame = inner_frame(white.shape)
    sx, sy = (int(round(v)) for v in m_zu_px(1.3, 1.85))
    marker, _ = ndimage.label(white & frame)
    plate = frame & ~(marker == marker[sy, sx])
    plate = ndimage.binary_opening(plate, iterations=1)
    marker, n = ndimage.label(plate)
    plate = marker == 1 + np.argmax(ndimage.sum(plate, marker, range(1, n + 1)))
    fc, wc = color_table(c, 54, 624, lambda py: 10e-3 - (py - 53.75) / 143.0 * 1e-3)
    value_list = values_from_color(c, fc, wc, plate & ~white)
    return plate, value_list


# --- Rippen und Steg aus (d) ------------------------------------------------------------
def ribs_from_d(values_d, mask):
    ys, xs = np.nonzero(mask)
    best = None
    for degree in np.arange(-50.0, -15.0, 0.25):  # sie steigen nach rechts: im Bild negativ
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
        pieces = np.split(l, np.nonzero(np.diff(l) > 25)[0] + 1)  # der Steg kreuzt: bis 25 px
        piece = max(pieces, key=lambda s: s[-1] - s[0])
        a, b = piece[0], piece[-1]
        points, total = [], []
        for t in np.linspace(a, b, 9):
            px = t * np.cos(w) - q * np.sin(w)
            py = t * np.sin(w) + q * np.cos(w)
            window = is_open & (np.abs(longitudinal - t) < 6)
            v = values_d[ys[window], xs[window]]
            v = v[~np.isnan(v)]
            points.append(px_zu_m(px, py))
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
            continue  # eine Kreuzung mit einer Rippe
        line_shape.append(px_zu_m(g[:, 0].mean(), g[:, 1].mean()))
        v = values_d[g[:, 1], g[:, 0]]
        v = v[~np.isnan(v)]
        total.append(float(np.median(v)) if len(v) else np.nan)
    return line_shape, list(sliding_median(total, 7))


# --- Abb. 2 (a) auflegen ----------------------------------------------------------------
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


# --- Bauplan ----------------------------------------------------------------------------
def distance_to_line(p, line_shape):
    best = np.inf
    for k in range(len(line_shape) - 1):
        a, b = np.array(line_shape[k]), np.array(line_shape[k + 1])
        ab = b - a
        t = np.clip(np.dot(np.array(p) - a, ab) / max(np.dot(ab, ab), 1e-12), 0.0, 1.0)
        best = min(best, float(np.hypot(*(np.array(p) - (a + t * ab)))))
    return best


def position_on_line(p, line_shape):
    """Bogenlaenge des naechsten Punktes der Linie."""
    best, s_best, s = np.inf, 0.0, 0.0
    for k in range(len(line_shape) - 1):
        a, b = np.array(line_shape[k]), np.array(line_shape[k + 1])
        ab = b - a
        l = float(np.hypot(*ab))
        t = np.clip(np.dot(np.array(p) - a, ab) / max(l * l, 1e-12), 0.0, 1.0)
        d = float(np.hypot(*(np.array(p) - (a + t * ab))))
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
    """Der Wert am naechsten Punkt der Linie, linear zwischen ihren Stuetzpunkten."""
    best, v_best = np.inf, value_list[0]
    for k in range(len(line_shape) - 1):
        a, b = np.array(line_shape[k]), np.array(line_shape[k + 1])
        ab = b - a
        t = float(np.clip(np.dot(np.array(p) - a, ab) / max(np.dot(ab, ab), 1e-12), 0.0, 1.0))
        d = float(np.hypot(*(np.array(p) - (a + t * ab))))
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
    rim_c = np.array([px_zu_m(*p) for p in path_c[::2]])
    rim_c = rim_c[(rim_c[:, 0] > 0.08) & (rim_c[:, 0] < 1.36) & (rim_c[:, 1] > 0.04) & (rim_c[:, 1] < 1.92)]
    p_m = np.array([points[k] for k in sorted(points)])
    contour, magenta_m = outline_from_a(a, p_m, rim_c)

    # den Steg so legen, dass er am Ende des Bass-Arms beginnt und im Diskant endet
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
    bridge_px = simplified([m_zu_px(*p) for p in bridge], 0.5)
    keep = [min(range(len(bridge)), key=lambda i: np.hypot(*(np.array(m_zu_px(*bridge[i])) - q))) for q in bridge_px]
    bridge = [bridge[i] for i in keep]
    bridge_total = [bridge_total[i] for i in keep]

    # Dickenraster ueber den ganzen Umriss
    um = np.array(contour)
    x0, y0 = um.min(axis=0)
    x1, y1 = um.max(axis=0)
    nx, ny = int(np.ceil((x1 - x0) / GRID_M)), int(np.ceil((y1 - y0) / GRID_M))
    origin_point = (x0 + GRID_M / 2, y0 + GRID_M / 2)
    raw = np.full((ny, nx), np.nan)
    inside = np.zeros((ny, nx), bool)
    r = GRID_M * PX_JE_M / 2
    for j in range(ny):
        for i in range(nx):
            xm, ym = origin_point[0] + i * GRID_M, origin_point[1] + j * GRID_M
            inside[j, i] = inner(contour, (xm, ym))
            if not inside[j, i]:
                continue
            px, py = m_zu_px(xm, ym)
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

    # Rippen von oben (Bass) nach unten (Diskant), Breite 25 → 21 mm (MAESSTRO Tab. 1)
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

    # Stegpunkte: C1 … B7 aus Anhang A, A0 … B0 und C8 entlang des Stegs verlaengert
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

    # Hoerorte (BM6-1 a): ein Stereopaar 12 cm ueber den Saiten (wie Salamander), ueber den
    # Stegpunkten der Tasten am ersten und dritten Viertel der Tastatur; z ueber der Mittelflaeche
    # der Platte — die Oberseite des Stegs liegt eine halbe Plattendicke plus die Steghoehe darueber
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
            # Fassung 4 (S196, KQ7 a): Loecher in der Platte — der Boden des Fluegels hat keine
            "holes": [],
        },
        "ribs": ribs_r,
        "bridges": ribs_s,
        "bridgePoints": all_,
        "listeningPoints": listening_points,
        # Fassung 3 (S160): die Rueckseite (HU4 a, aus — an den Hoerorten 12 cm ueber den Saiten wirkt der
        # Kurzschluss nicht, Befund HU4) und das Daempfungsgesetz (HU4-1 a)
        "backside": {"rimDepth": 0.0, "shadowHz": 0.0,
                     "source": "off (HU4 a, S160): at listening points 12 cm above the strings the acoustic short "
                               "circuit does not act (near field); kept for far-field listening points"},
        "damping": {"a": 2.0e-5, "b": 0.07, "c": 4.5,
                    "source": "a and b after Chabassier & Durufle, RT-0425 (2012) Eq. 1, read as a polynomial in f "
                              "(finding S148); c = 4.5 1/s (HU4-1 a, S160) lifts the lowest modes to the loss factors "
                              "measured on soundboards, 1 to 3 % with a mean of 2.3 % (Ege, Boutillon & Rebillat 2013): "
                              "eta 3.0 % at 38 Hz, 2.3 % at 61 Hz, 1.5 % at 300 Hz to 1 kHz, 2.1 % at 3 kHz"},
        # Fassung 4 (S196, F-K1 a): der Hohlraum hinter der Platte — der Boden des Fluegels schliesst keinen ab
        # Fassung 5 (S197, KQ17 a): `openings` — Oeffnungen des Hohlraums ausserhalb der Platte, hier keine
        "cavity": {"volume": 0.0, "endCorrection": 1.7, "q": 30.0,
                   "source": "none: a piano soundboard closes no cavity", "openings": [], "kind": "singlePressure", "tube": {"sections": [], "q": 30.0, "source": ""},
                   "openingModel": "endCorrection", "surroundings": "wall",
                   "innerLoss": {"openings": [], "points": [], "source": ""}},
        "rim": {"support": "clamped", "rotationalStiffness": 0.0, "source": "assumed: rim clamped (every plan up to version 5 was computed this way)", "sections": []},
        "barOverlap": "first",
        "pointSprings": [],
    }

    # Pruefung: jeder Stegpunkt auf dem Steg (halbe Breite), Bericht der Zahlen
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
        z.line([m_zu_px(*p) for p in contour] + [m_zu_px(*contour[0])], fill=(0, 120, 255), width=1)
        z.line([m_zu_px(*p) for p in bridge], fill=(0, 200, 0), width=1)
        for l in ribs_r:
            z.line([m_zu_px(*p) for p in l["line"]], fill=(0, 0, 255), width=1)
        for p in all_:
            px, py = m_zu_px(p["x"], p["y"])
            color = (255, 0, 255) if p["source"].startswith("RT") else (0, 160, 255)
            z.ellipse([px - 2, py - 2, px + 2, py + 2], outline=color)
        b.resize((b.width * 2, b.height * 2), Image.NEAREST).save(image_path)
    return plan


def area(contour):
    u = np.array(contour)
    return abs(np.dot(u[:, 0], np.roll(u[:, 1], -1)) - np.dot(u[:, 1], np.roll(u[:, 0], -1))) / 2


# --- Glasboeden (S151, Stufe 31c-8, GB1 a, GL1 a, VA1 a) ------------------------------------
# Kalk-Natron-Floatglas, monolithisch, isotrop: Datenblaetter nach EN 572 (gegengelesen NGA FM05-12:
# 71,7 GPa, ν 0,22); η nach Cremer/Heckl ueber Irvine 2010 Tab. 7 (Spanne 0,6–2·10⁻³, die Mitte)
GLASS_DENSITY = 2500.0
GLASS_E = 70.0e9
GLASS_NU = 0.2
GLASS_ETA = 1.0e-3
GLASS_SOURCE = ("soda-lime float glass, monolithic: density, E and Poisson's ratio after European data sheets to "
               "EN 572 (NGA Glass Technical Paper FM05-12 (2023) gives 71.7 GPa and 0.22); loss factor 1e-3 after "
               "Cremer & Heckl via T. Irvine, Damping Properties of Materials (2010), Table 7, middle of 0.6-2e-3 "
               "(Ashby gives less). GL1 a.")


def thickness_in_grid(plate, p):
    """Die Plattendicke an p wie `plattendicke` in `baue`: die naechste Zelle des Rasters, ausserhalb
    der Wert `thickness`."""
    r = plate["thicknessGrid"]
    i = min(max(int(round((p[0] - r["origin"][0]) / r["step"])), 0), r["nx"] - 1)
    j = min(max(int(round((p[1] - r["origin"][1]) / r["step"])), 0), r["ny"] - 1)
    v = r["values"][j * r["nx"] + i]
    return plate["thickness"] if v is None else v


def glass_soundboards(steinway):
    """Zwei gedachte Instrumente (GB1 a, GL1 a): der Steinway D mit einer Platte aus Glas, Rippen und Steg
    bleiben Fichte und Buche. `steinway_d_glass` mit der Dicke des Holzbodens (9 → 6 mm),
    `steinway_d_glass_same_mass` mit dem Verlauf mal 380/2500 (gleiche Masse der Platte, 1,4 → 0,9 mm).
    Die Hoerorte behalten x, y; z folgt der halben Plattendicke. Bruch unter der Saitenlast ist nicht
    gerechnet; in der Daempfung fehlen Rand und Abstrahlung (DM1 a)."""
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
    """Bericht: Dicke und Masse der Platte je Glasboden gegen den Holzboden."""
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


# --- MAESSTRO-Pruefstein (S150, PF1 a, PF2 a) ---------------------------------------------
MAESSTRO_PLATE = 0.008                  # Tab. 1: Panel 8 mm
MAESSTRO_BRIDGE_BASS = 0.060               # Tab. 1: Bridge #1 (bass) 60 mm
MAESSTRO_BRIDGE_TREBLE = 0.020            # Tab. 1: Bridge #2 (treble) 20 mm
MAESSTRO_BRIDGE_WIDTH = 0.032             # Tab. 1: beide 32 mm
MAESSTRO_RIB_HEIGHT = (0.027, 0.017)    # Tab. 1: 27 (bass rib) bis 17 mm (treble rib)
MAESSTRO_RIB_WIDTH = (0.025, 0.021)   # Tab. 1: 25 (bass rib) bis 21 mm (treble rib)
MAESSTRO_GRAIN = 135.0                   # Tab. 1
MAESSTRO_ETA = 0.02                      # Tab. 2: 2 % je Werkstoff
LAST_BASS_KEY = 40                   # PF2 a: der Bass-Arm traegt 21–40 (Anhang A, Abb. 6)
# Abb. 4 (a), Liste der Rippen: „Rib15", Enden in mm (der Stichprobe nach PF1 a)
MAESSTRO_RIB15 = ((0.147, 1.694), (0.336, 1.850))
# PF3 a (S150): MAESSTRO hat 17 Rippen, RT-0425 16 — die siebzehnte liegt in der Diskant-Ecke, im
# Bild 23 px (rund 105 mm) hinter der sechzehnten (`--bild` misst die Abstaende); parallel zu
# unserer letzten Rippe, am Umriss so weit zurueck wie diese
MAESSTRO_CORNER_RIB_DISTANCE = 0.105


def intersection_with_outline(a, direction, contour):
    """Die Parameter t, bei denen die Gerade a + t·richtung den Umriss schneidet, aufsteigend."""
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
    """Die siebzehnte Rippe (PF3 a): parallel zur letzten, um MAESSTRO_ECKRIPPE_ABSTAND weiter von der
    vorletzten weg; das Stueck im Umriss, das den Diskant-Steg kreuzt, an beiden Enden so weit
    zurueck wie die letzte Rippe im Mittel vom Rand."""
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
    # wie weit die letzte Rippe laengs ihrer Linie vor dem Umriss endet
    tl = intersection_with_outline(last[0], direction, contour)
    end = float(np.dot(last[-1] - last[0], direction))
    cleaned = max(t for t in tl if t <= 1e-9)
    output_json = min(t for t in tl if t >= end - 1e-9)
    back = 0.5 * ((0.0 - cleaned) + (output_json - end))
    return [tuple(a + t * direction) for t in np.linspace(t0 + back, t1 - back, 9)]


def point_extended(s, line_shape):
    """Der Punkt bei Bogenlaenge s; vor dem Anfang und hinter dem Ende geradeaus weiter."""
    length = position_on_line(line_shape[-1], line_shape)
    if s < 0.0:
        a, b = np.array(line_shape[0]), np.array(line_shape[1])
        return tuple(a + (b - a) / np.hypot(*(b - a)) * s)
    if s > length:
        a, b = np.array(line_shape[-2]), np.array(line_shape[-1])
        return tuple(b + (b - a) / np.hypot(*(b - a)) * (s - length))
    return point_on_line(s, line_shape)


def partial_line(line_shape, sa, sb):
    """Das Stueck der Linie zwischen den Bogenlaengen sa < sb, mit den Endpunkten (auch ueber die Linie hinaus)."""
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
    """Der Pruefstein von MAESSTRO (Elie, Cotte & Boutillon 2022, „RP"): Umriss, Rippenlinien und
    Stegpunkte wie im Steinway D aus RT-0425, darauf die Vereinfachungen aus Text und Tab. 1–2.

    Der Steg wird geteilt (PF2 a): RT-0425 zeichnet ihn mit einem Haken durchgehend, MAESSTRO
    Abb. 4 und 6 zeigen zwei Stege. Der Bass-Steg traegt die Tasten 21–40 (der Bass-Arm, auf dem
    Anhang A sie hat; Abb. 6 springt zwischen Index 17 und 18 = MIDI 40 und 41, Index 1 = C1), der
    Diskant-Steg 41–108. Jeder endet einen Tastenabstand hinter seiner aeussersten Taste; der Haken
    dazwischen entfaellt."""
    line_shape = [tuple(p) for p in steinway["bridges"][0]["line"]]
    points = {p["key"]: (p["x"], p["y"]) for p in steinway["bridgePoints"]}
    s = {k: position_on_line(p, line_shape) for k, p in points.items()}
    bass = [k for k in points if k <= LAST_BASS_KEY]
    treble = [k for k in points if k > LAST_BASS_KEY]
    # der Bass-Steg laeuft von Taste 40 (Anfang der Linie) zu A0, der Diskant-Steg von F2 zu C8; jedes der
    # vier Enden einen Tastenabstand hinter der aeussersten Taste (PF2 a), wo noetig ueber die Linie hinaus
    def step(k, neighbor):
        return abs(s[k] - s[neighbor])

    high, low = max(bass), min(bass)  # 40 und 21
    bass_start = s[high] - step(high, high - 1)
    bass_end = s[low] + step(low, low + 1)
    first, last = min(treble), max(treble)  # 41 und 108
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
    # die 16 Rippen von RT-0425 (von Bass nach Diskant sortiert) und die siebzehnte in der Diskant-Ecke
    # (PF3 a); Hoehe und Breite nach Tab. 1 von der Bass- bis zur Diskant-Rippe ueber alle 17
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

    # Hoerorte an denselben Stellen, z mit der Steghoehe des Steges, auf dem die Taste liegt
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
    """Bericht der Zahlen, die PF1 a gegen Abb. 4 (a) prueft; bricht ab, wenn ein Stegpunkt nicht
    auf seinem Steg liegt."""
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
    da = distance_to_line(a, [tuple(p) for p in next_["line"]])
    db = distance_to_line(b, [tuple(p) for p in next_["line"]])
    print(f"Spot check Rib15 from Fig. 4 (a): angle {w15:.1f} degrees; nearest rib {next_['name']}, "
          f"ends off by {da * 1e3:.0f} and {db * 1e3:.0f} mm")


def variants(rp):
    """Die drei veraenderten Fluegel aus MAESSTRO §3.2 (S151, VA1 a), je „similar to the reference piano
    RP except …“: MP1 die Platte doppelt so dick (16 mm), MP2 „inter-rib spacing twice as RP (see
    Fig. 4b)“ — Abb. 4 (b) zeigt 9 Rippen, die Bass-Rippe und jede zweite danach bis zur Eckrippe,
    jede mit ihren Massen aus RP —, MP3 „without ribs: all ribs have been removed and the bridges are
    the only superstructures“. Die Hoerorte behalten x, y; z folgt der Plattendicke."""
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
    """Bericht: Masse und Rippen je Variante gegen RP (Masse ueber Flaeche und Leisten, wie `masse`)."""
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
    """Legt den Pruefstein auf Abb. 4 (a) — mit `spalten=(650, 1094)` eine Variante auf Abb. 4 (b): der
    Umriss (blau im Bildschirmfoto) bestimmt Massstab und Versatz (ein Massstab fuer beide Achsen,
    eingepasst ueber den Abstand der Randpunkte)."""
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["pdfimages", "-f", "6", "-l", "6", "-png", maesstro_pdf, str(Path(tmp) / "a")], check=True)
        filled = np.asarray(Image.open(Path(tmp) / "a-000.png").convert("RGB")).astype(int)
    a = filled[:, columns[0]:columns[1]]  # (a) rechts der Bedienleiste, (b) die rechte Haelfte
    r, g, b = a[:, :, 0], a[:, :, 1], a[:, :, 2]
    blue = (b > 215) & (b - r > 30)  # der Umriss ist blass, etwa (195, 220, 245)
    blue[:60, :] = False  # Kopf des Fensters
    blue[:, :25] = False  # Rand der Bedienleiste; die Linie zerfaellt im JPEG in Stuecke — alle zaehlen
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
        # in beide Richtungen: unser Umriss zum Rand im Bild und der Rand im Bild zu unserem Umriss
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

    # die Rippen von MAESSTRO (gruen): Richtung aus der schaerfsten Haeufung, Abstand der Spitzen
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
        if smooth[k] == smooth[k - 2:k + 3].max() and smooth[k] > 0.1 * smooth.max():  # die kurzen im Diskant
            if peaks and k - peaks[-1] < 6:
                if smooth[k] > smooth[peaks[-1]]:
                    peaks[-1] = k
            else:
                peaks.append(k)
    placements = [(edges[k] + edges[k + 1]) / 2 for k in peaks]
    point_distances = [d_px * 1e3 / t[0] for d_px in np.diff(placements)]
    print(f"Ribs in Fig. 4 {part} (green, in (a) with the selected Rib15): {len(placements)}, angle {-best[1]:.1f} Grad, "
          f"distance {min(point_distances):.0f} … {max(point_distances):.0f} mm")

    # die Stege von MAESSTRO (rosa) gegen unsere: Abstand jedes rosa Pixels zum naechsten Steg
    rosa = (r - g > 15) & (b - g > 10)  # etwa (249, 220, 242); der blasse Umriss hat r < g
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
