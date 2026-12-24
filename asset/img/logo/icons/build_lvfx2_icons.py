"""Icons bauen, die aus `lumiviz.ico` abgeleitet sind (Session 88).

Aufruf (normales Python mit Pillow):

    python asset/img/logo/icons/build_lvfx2_icons.py

Erzeugt vierundzwanzig .ico (16–256 px) neben diesem Skript:

- `lumiviz_lvfx2.ico`   „Stapel"  — das Icon vorn, zwei abgedunkelte Kopien
                        versetzt dahinter. Das Datei-Icon fuer `.lvfx2`
                        (Preset-Stapel; Entscheid Patrik S88).
- `lumiviz_marke.ico`   „Marke"   — das Icon ganz, unten rechts eine runde
                        Marke mit drei Ebenen in den Logofarben. Reserve.
- `lumiviz_karaoke.ico` „Marke" mit Mikrofon im Kreis — das Datei-Icon fuer
                        Karaoke-Presets `.lvkar` (Session 89). Die Marke ist
                        eine Familie: je Verwendung ein Zeichen im Kreis.
- `lumiviz_trail.ico`   „Marke" mit Schweif im Kreis — das Datei-Icon fuer
                        Trail-Presets `.lvtrail` (Session 92, Entscheid
                        Patrik: der Komet bleibt auch in 32 px als Bewegung
                        lesbar). In der App traegt es jede Effect List, die
                        einen Lyrics Trail enthaelt.
- acht weitere aus der Familie „Marke" (Session 120), je `lumiviz_<endung>.ico`:
                        `lvloop` (Schritt-Raster mit Bogen zurueck), `lvinst`
                        (Klaviertasten), `lvcontour` (Kontur mit Stift),
                        `lvdata` (Ablage mit Pfeil), `lvfade` (Keil), `lvshape`
                        (Huegel), `lvmute` (Lautsprecher mit Kreuz), `grad`
                        (Verlauf).
- `lumiviz_lvkit.ico`   „Marke" mit einer Snare und zwei gekreuzten Sticks —
                        das Datei-Icon fuer Kits `.lvkit` (Session 124;
                        Entscheide Patrik I1 a, I2 a: am Vorschaublatt aus
                        drei Fassungen gewaehlt).
- `lumiviz_lvchord.ico` „Marke" mit einem Griffbild — das Datei-Icon fuer Akkorde
                        `.lvchord` (Session 137, Entscheid S-T3 a).
- `lumiviz_lvinstbodyplan.ico` „Marke" mit dem Umriss eines Resonanzbodens, Rippen und
                        Steg — das Datei-Icon fuer Bauplaene `.lvinstbodyplan`;
  `lumiviz_lvinstbody.ico` derselbe Umriss mit einer Mode — fuer Koerper
                        `.lvinstbody` (Session 147, Entscheid IC1 a). Der Umriss
                        kommt aus `asset/loop/instrument_bodies/steinway_d.lvinstbodyplan`.
- `lumiviz_lvpattern.ico`, `lumiviz_lvclip.ico`, `lumiviz_lvtrack.ico` „Marke" mit Noten
                        einer Piano-Roll, einem Clip mit Wiederholung, einer Zeile mit drei
                        Clips — die Datei-Icons fuer Muster, Clips und Spuren (Session 167,
                        Loop Stufe 33).
- `lumiviz_lvchords.ico` „Marke" mit drei Griffbildern hintereinander — das Datei-Icon fuer
                        die Sammlungen der mitgelieferten Akkorde `.lvchords` (Session 167, I1 a).
- `lumiviz_lvp.ico`     „Marke" mit fuenf Equalizer-Balken — das Datei-Icon fuer die Presets
                        der klassischen Visualizer `.lvp` (Session 167, I1 a).
- `lumiviz_faecher.ico` „Faecher" — drei gleich grosse Icons diagonal
                        gestaffelt. Reserve.
- `lumiviz_lvcomp.ico`  der Faecher mit Zeitstrahl und Abspielmarke — das
                        Datei-Icon fuer Kompositionen des Composers `.lvcomp`
                        (Session 100).
- `lumiviz_app.ico`     das Icon der App: `lumiviz.ico` auf ein Quadrat gesetzt,
                        in den ueblichen Stufen — fuer die Icon-Ressource der
                        Exe (Session 100).

Die Reserve-Icons sind noch ohne Verwendung (Ideen in `README.md`).
`lumiviz.ico` selbst ist Handarbeit und wird nur gelesen.
"""
import json
import math
import pathlib
import sys

from PIL import Image, ImageDraw, ImageEnhance, ImageFilter

FOLDER = pathlib.Path(__file__).parent
SIZES = (16, 24, 32, 48, 64, 128, 256)
K = 1024  # Arbeitsgroesse; die Stufen werden daraus heruntergerechnet


def source() -> Image.Image:
    ico = Image.open(FOLDER / "lumiviz.ico")
    ico.size = max(ico.info["sizes"])  # die groesste enthaltene Stufe
    ico.load()
    return ico.convert("RGBA")


def square(img: Image.Image, edge: int) -> Image.Image:
    """Unverzerrt auf ein Quadrat setzen (das Original ist nicht quadratisch)."""
    f = edge / max(img.size)
    tiny = img.resize((round(img.width * f), round(img.height * f)), Image.LANCZOS)
    out = Image.new("RGBA", (edge, edge), (0, 0, 0, 0))
    out.alpha_composite(tiny, ((edge - tiny.width) // 2, (edge - tiny.height) // 2))
    return out


def dimmed(img: Image.Image, bright: float, saturation: float) -> Image.Image:
    r, g, b, a = img.split()
    rgb = Image.merge("RGB", (r, g, b))
    rgb = ImageEnhance.Color(rgb).enhance(saturation)
    rgb = ImageEnhance.Brightness(rgb).enhance(bright)
    return Image.merge("RGBA", (*rgb.split(), a))


def with_shadow(target_path: Image.Image, placement: Image.Image, x: int, y: int, radius: int,
                 deck: float) -> None:
    """`lage` bei (x, y) auflegen, darunter ein weicher Schatten nach rechts unten."""
    alpha = placement.split()[3].filter(ImageFilter.GaussianBlur(radius))
    shadow = Image.new("RGBA", placement.size, (0, 0, 0, 0))
    shadow.putalpha(alpha.point(lambda v: int(v * deck)))
    sx = min(x + radius // 2, target_path.width - placement.width)
    sy = min(y + radius // 2, target_path.height - placement.height)
    target_path.alpha_composite(shadow, (sx, sy))
    target_path.alpha_composite(placement, (x, y))


def batch(icon: Image.Image) -> Image.Image:
    out = Image.new("RGBA", (K, K), (0, 0, 0, 0))
    part = square(icon, int(K * 0.74))
    step = int(K * 0.125)
    # hinten -> vorn: (Stufe, Helligkeit, Saettigung)
    for i, bright, saturation in ((2, 0.42, 0.55), (1, 0.66, 0.8), (0, 1.0, 1.0)):
        with_shadow(out, dimmed(part, bright, saturation), i * step,
                     K - part.height - i * step, 18, 0.55)
    return out


CYAN, MAGENTA, BERNSTEIN = (0, 229, 255), (255, 79, 163), (255, 176, 32)  # Logofarben
BRAND_BACKGROUND = (24, 27, 33, 255)


def glyph_layers(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Drei Rauten uebereinander (Ebenen), in den Farben des Logos."""
    b, h = int(r * 0.62), int(r * 0.26)
    for i, color in enumerate((CYAN, MAGENTA, BERNSTEIN)):
        my = cy - int(r * 0.36) + i * int(r * 0.36)
        diamond = [(cx, my - h), (cx + b, my), (cx, my + h), (cx - b, my)]
        d.polygon(diamond, fill=BRAND_BACKGROUND)
        d.line(diamond + [diamond[0]], fill=(*color, 255), width=16, joint="curve")


def glyph_microphone(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Mikrofon: Kapsel, Buegel, Stiel und Fuss — gefuellt, damit es klein lesbar bleibt."""
    kb = int(r * 0.24)                    # halbe Kapselbreite
    top, bottom = cy - int(r * 0.66), cy + int(r * 0.10)
    d.rounded_rectangle((cx - kb, top, cx + kb, bottom), radius=kb, fill=(*CYAN, 255))
    bb = int(r * 0.44)                    # halbe Buegelbreite
    by = cy - int(r * 0.08)               # Mitte des Buegel-Bogens
    d.arc((cx - bb, by - bb, cx + bb, by + bb), start=0, end=180, fill=(*MAGENTA, 255), width=18)
    foot = cy + int(r * 0.66)
    d.line([(cx, by + bb - 4), (cx, foot)], fill=(*BERNSTEIN, 255), width=18)
    d.line([(cx - int(r * 0.30), foot), (cx + int(r * 0.30), foot)], fill=(*BERNSTEIN, 255),
           width=18)


def glyph_trail(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Komet: ein Kopf rechts, drei Striche ziehen nach links weg (Nachwehen)."""
    header = int(r * 0.22)
    kx = cx + int(r * 0.40)
    thickness = int(r * 0.13)
    for dy, length, color in ((-0.34, 0.55, BERNSTEIN), (0.0, 0.85, MAGENTA),
                              (0.34, 0.55, BERNSTEIN)):
        y = cy + int(r * dy)
        d.rounded_rectangle((kx - int(r * length) - header, y - thickness // 2, kx - header // 2,
                             y + thickness // 2), radius=thickness // 2, fill=(*color, 255))
    d.ellipse((kx - header, cy - header, kx + header, cy + header), fill=(*CYAN, 255))


# --- acht weitere Zeichen (Session 120, Entscheid Patrik I1 a: jede Dateiart
# ohne Icon bekommt die Marke mit ihrem Zeichen; die Zeichen an vier
# Vorschaublaettern gewaehlt). Gefuellte Flaechen statt duenner Striche, damit
# bei 32 px etwas stehen bleibt. ---------------------------------------------

EMPTY = (70, 76, 88, 255)  # ein nicht gesetzter Schritt im Raster


def glyph_loop(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Schritt-Raster wie im Drum-Editor (zwei Spuren, vier Schritte), darueber
    ein Bogen vom letzten Schritt zurueck zum ersten."""
    z, gap = int(r * 0.24), int(r * 0.07)
    breadth = 4 * z + 3 * gap
    x0, y0 = cx - breadth // 2, cy + int(r * 0.04)
    for row, (color, steps) in enumerate(((CYAN, (1, 0, 1, 1)), (MAGENTA, (0, 1, 0, 1)))):
        for column, an in enumerate(steps):
            x, y = x0 + column * (z + gap), y0 + row * (z + gap)
            d.rounded_rectangle((x, y, x + z, y + z), radius=int(z * 0.22),
                                fill=(*color, 255) if an else EMPTY)
    rx, ry = (breadth - z) // 2, int(r * 0.42)
    yc = y0 - int(r * 0.24)               # Mitte des Bogens; die Spitze endet ueber dem Raster
    d.arc((cx - rx, yc - ry, cx + rx, yc + ry), start=190, end=360, fill=(*BERNSTEIN, 255),
          width=int(r * 0.15))
    s = int(r * 0.18)
    d.polygon([(cx - rx - s, yc - int(r * 0.08)), (cx - rx + s, yc - int(r * 0.08)),
               (cx - rx, yc + int(r * 0.13))], fill=(*BERNSTEIN, 255))


def glyph_keys(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Drei Klaviertasten in den Logofarben, zwei schwarze dazwischen."""
    b, h, gap = int(r * 0.30), int(r * 0.62), int(r * 0.06)
    x0 = cx - (3 * b + 2 * gap) // 2
    for i, color in enumerate((CYAN, MAGENTA, BERNSTEIN)):
        x = x0 + i * (b + gap)
        d.rounded_rectangle((x, cy - h, x + b, cy + h), radius=int(b * 0.25), fill=(*color, 255))
    sb = int(r * 0.20)
    for i in (1, 2):
        x = x0 + i * (b + gap) - gap // 2
        d.rectangle((x - sb // 2, cy - h - 2, x + sb // 2, cy + int(h * 0.15)), fill=BRAND_BACKGROUND)


def glyph_contour(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Eine geschlossene Form mit kraeftigem Rand, darauf der Stift als Punkt."""
    radius = r * 0.50
    points = []
    for i in range(121):
        t = 2 * math.pi * i / 120
        rad = radius * (1 + 0.28 * math.cos(3 * t + 0.6))
        points.append((cx + rad * math.cos(t), cy + rad * math.sin(t)))
    d.polygon(points, fill=(150, 46, 96, 255))  # Magenta, abgedunkelt
    d.line(points, fill=(*CYAN, 255), width=34, joint="curve")
    px, py = points[58]
    k = int(r * 0.20)
    d.ellipse((px - k - 8, py - k - 8, px + k + 8, py + k + 8), fill=BRAND_BACKGROUND)
    d.ellipse((px - k, py - k, px + k, py + k), fill=(*BERNSTEIN, 255))


def glyph_store(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Eine gefuellte Ablage, ein Pfeil faellt hinein (Export der eigenen Daten)."""
    b = int(r * 0.58)
    d.rounded_rectangle((cx - b, cy + int(r * 0.10), cx + b, cy + int(r * 0.58)),
                        radius=int(r * 0.10), fill=(*BERNSTEIN, 255))
    peak, s, shaft = cy + int(r * 0.40), int(r * 0.34), int(r * 0.12)
    top = cy - int(r * 0.68)
    # erst dunkel und etwas groesser (der Rand ueber der Ablage), dann der Pfeil
    for rim, color in ((int(r * 0.07), BRAND_BACKGROUND), (0, (*CYAN, 255))):
        d.rectangle((cx - shaft - rim, top - rim, cx + shaft + rim, peak - s + 2),
                    fill=color)
        d.polygon([(cx - s - rim * 2, peak - s - rim), (cx + s + rim * 2, peak - s - rim),
                   (cx, peak + rim * 2)], fill=color)


def glyph_fade(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Die Flaeche unter einer ansteigenden Kurve: ein Keil auf einer Grundlinie."""
    b, h = int(r * 0.60), int(r * 0.44)
    points = []
    for i in range(41):
        u = i / 40
        points.append((cx - b + 2 * b * u, cy + h - 2 * h * u * u * (3 - 2 * u)))
    d.polygon(points + [(cx + b, cy + h), (cx - b, cy + h)], fill=(*CYAN, 255))
    d.line([(cx - b, cy + h), (cx + b, cy + h)], fill=(*BERNSTEIN, 255), width=24)


def glyph_piece(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Ein Huegel mitten auf der Grundlinie: ein Stueck der Pegelkurve."""
    b, h = int(r * 0.62), int(r * 0.44)
    points = []
    for i in range(61):
        u = i / 60
        v = 0.0 if u < 0.2 or u > 0.8 else 0.5 * (1 - math.cos(2 * math.pi * (u - 0.2) / 0.6))
        points.append((cx - b + 2 * b * u, cy + h - 2 * h * v))
    d.polygon(points, fill=(*MAGENTA, 255))
    d.line([(cx - b, cy + h), (cx + b, cy + h)], fill=(*BERNSTEIN, 255), width=24)


def glyph_muted(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Ein Lautsprecher, daneben ein Kreuz."""
    x = cx - int(r * 0.58)
    k, g = int(r * 0.18), int(r * 0.46)
    d.polygon([(x, cy - k), (x + int(r * 0.24), cy - k), (x + int(r * 0.56), cy - g),
               (x + int(r * 0.56), cy + g), (x + int(r * 0.24), cy + k), (x, cy + k)],
              fill=(*CYAN, 255))
    a, m = int(r * 0.22), cx + int(r * 0.36)
    d.line([(m - a, cy - a), (m + a, cy + a)], fill=(*MAGENTA, 255), width=22)
    d.line([(m - a, cy + a), (m + a, cy - a)], fill=(*MAGENTA, 255), width=22)


def glyph_gradient(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Ein Balken, der von Cyan ueber Magenta nach Bernstein laeuft."""
    b, h = int(r * 0.62), int(r * 0.30)
    for x in range(-b, b + 1):
        u = (x + b) / (2 * b)
        from_, target, v = (CYAN, MAGENTA, u * 2) if u < 0.5 else (MAGENTA, BERNSTEIN, u * 2 - 1)
        color = tuple(round(from_[i] + (target[i] - from_[i]) * v) for i in range(3))
        d.line([(cx + x, cy - h), (cx + x, cy + h)], fill=(*color, 255), width=1)
    d.rectangle((cx - b, cy - h, cx + b, cy + h), outline=(235, 235, 235, 255), width=10)


def glyph_drum(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Eine Snare von der Seite — Kessel in Magenta, das Fell als Ellipse in Cyan —,
    darueber zwei gekreuzte Sticks in Bernstein (Session 124, I2 a: Fassung A)."""
    b = int(r * 0.58)
    top, bottom = cy - int(r * 0.02), cy + int(r * 0.50)
    e = int(r * 0.16)
    d.rectangle((cx - b, top, cx + b, bottom), fill=(*MAGENTA, 255))
    d.ellipse((cx - b, bottom - e, cx + b, bottom + e), fill=(*MAGENTA, 255))
    d.ellipse((cx - b, top - e, cx + b, top + e), fill=(*CYAN, 255))
    w = int(r * 0.12)
    for vz in (-1, 1):
        x0, y0 = cx - vz * int(r * 0.20), top - int(r * 0.08)
        d.line([(x0, y0), (cx + vz * int(r * 0.62), cy - int(r * 0.66))], fill=(*BERNSTEIN, 255), width=w)
        k = int(w * 0.85)  # die Spitze des Sticks
        d.ellipse((x0 - k, y0 - k, x0 + k, y0 + k), fill=(*BERNSTEIN, 255))


def glyph_chord_diagram(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Ein Griffbild (Session 137, Entscheid S-T3 a; Wunsch Patrik: „das Motiv ein
    Griffbild"): vier Saiten, oben der Sattel, drei Buende, darauf drei Finger in den
    Farben des Logos — nur vier Saiten, damit es bei 32 px lesbar bleibt."""
    b, h = int(r * 0.56), int(r * 0.62)
    left, right, top, bottom = cx - b, cx + b, cy - h, cy + h
    bright = (235, 235, 235, 255)
    d.rectangle((left - 6, top - int(r * 0.07), right + 6, top + int(r * 0.07)), fill=bright)  # der Sattel
    for i in range(1, 4):
        y = top + (bottom - top) * i // 3
        d.line([(left, y), (right, y)], fill=(150, 156, 168, 255), width=12)
    for i in range(4):
        x = left + (right - left) * i // 3
        d.line([(x, top), (x, bottom)], fill=bright, width=14)
    k = int(r * 0.17)
    for string_index, fret, color in ((1, 0, CYAN), (2, 1, MAGENTA), (3, 1, BERNSTEIN)):
        x = left + (right - left) * string_index // 3
        y = top + (bottom - top) * (2 * fret + 1) // 6
        d.ellipse((x - k, y - k, x + k, y + k), fill=(*color, 255))


def glyph_bars(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Das Preset eines klassischen Visualizers (Session 167, `.lvp`, nach I1 a): fuenf
    Balken eines Equalizers in den Farben des Logos, auf einer gemeinsamen Grundlinie."""
    pitches = (0.45, 0.80, 1.00, 0.62, 0.35)
    colors = (CYAN, CYAN, MAGENTA, BERNSTEIN, BERNSTEIN)
    b, gap = int(r * 0.20), int(r * 0.07)
    x0 = cx - (5 * b + 4 * gap) // 2
    bottom = cy + int(r * 0.50)
    for i, (rise, color) in enumerate(zip(pitches, colors)):
        x = x0 + i * (b + gap)
        d.rounded_rectangle((x, bottom - int(r * 1.00 * rise), x + b, bottom), radius=int(b * 0.25),
                            fill=(*color, 255))


def glyph_chord_diagrams(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Eine Sammlung von Akkorden (Session 167, `.lvchords`, nach I1 a): drei kleine
    Griffbilder hintereinander, das vordere mit Fingern in den Farben des Logos."""
    bright = (235, 235, 235, 255)
    b, h = int(r * 0.30), int(r * 0.38)
    for velocity_level, (dx, dy) in enumerate(((-0.22, -0.24), (0.0, -0.02), (0.22, 0.20))):
        x0, y0 = cx + int(r * dx) - b, cy + int(r * dy) - h
        front = velocity_level == 2
        d.rectangle((x0 - 8, y0 - 8, x0 + 2 * b + 8, y0 + 2 * h + 8), fill=BRAND_BACKGROUND)
        color = bright if front else (120, 126, 138, 255)
        d.rectangle((x0, y0 - 10, x0 + 2 * b, y0 + 10), fill=color)  # der Sattel
        for i in range(1, 3):
            y = y0 + 2 * h * i // 3
            d.line([(x0, y), (x0 + 2 * b, y)], fill=(150, 156, 168, 255), width=9)
        for i in range(4):
            x = x0 + 2 * b * i // 3
            d.line([(x, y0), (x, y0 + 2 * h)], fill=color, width=10)
        if front:
            k = int(r * 0.11)
            for string_index, fret, f in ((1, 0, CYAN), (2, 1, MAGENTA), (3, 1, BERNSTEIN)):
                x = x0 + 2 * b * string_index // 3
                y = y0 + 2 * h * (2 * fret + 1) // 6
                d.ellipse((x - k, y - k, x + k, y + k), fill=(*f, 255))


# --- Muster, Clip und Spur als Dateien (Session 167, Loop Stufe 33, Wunsch Patrik) ------------

def glyph_pattern(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Ein Muster, wie es im Editor steht: vier Noten als Balken einer Piano-Roll,
    versetzt in Zeit und Hoehe, in den Farben des Logos."""
    h = int(r * 0.22)
    left, right = cx - int(r * 0.62), cx + int(r * 0.62)
    breadth = right - left
    for row, (from_, to, color) in enumerate(((0.00, 0.40, CYAN), (0.30, 0.62, MAGENTA),
                                                (0.55, 1.00, BERNSTEIN), (0.00, 0.22, MAGENTA))):
        y = cy - int(r * 0.58) + row * int(r * 0.32)
        d.rounded_rectangle((left + int(breadth * from_), y, left + int(breadth * to), y + h),
                            radius=int(h * 0.35), fill=(*color, 255))


def glyph_clip(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Ein Clip wie auf der Taktachse: ein Block, in der Mitte die Naht zur Wiederholung,
    darin dieselben zwei Noten zweimal."""
    left, right = cx - int(r * 0.70), cx + int(r * 0.70)
    top, bottom = cy - int(r * 0.42), cy + int(r * 0.42)
    d.rounded_rectangle((left, top, right, bottom), radius=int(r * 0.14), fill=(40, 120, 160, 255),
                        outline=(*CYAN, 255), width=14)
    center = cx
    for y in range(top + 18, bottom - 18, 44):  # die Naht gestrichelt
        d.line([(center, y), (center, y + 24)], fill=(235, 235, 235, 255), width=12)
    h = int(r * 0.13)
    for start in (left, center):
        x = start + int(r * 0.12)
        d.rounded_rectangle((x, cy - int(r * 0.24), x + int(r * 0.30), cy - int(r * 0.24) + h),
                            radius=int(h * 0.4), fill=(*BERNSTEIN, 255))
        d.rounded_rectangle((x + int(r * 0.22), cy + int(r * 0.08), x + int(r * 0.50), cy + int(r * 0.08) + h),
                            radius=int(h * 0.4), fill=(*MAGENTA, 255))


def glyph_lane(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Eine Spur: eine Zeile der Taktachse mit drei Clips hintereinander."""
    left, right = cx - int(r * 0.78), cx + int(r * 0.78)
    top, bottom = cy - int(r * 0.30), cy + int(r * 0.30)
    d.rectangle((left, top - 10, right, bottom + 10), fill=EMPTY)
    gap = int(r * 0.06)
    parts = ((0.00, 0.38, CYAN), (0.38, 0.62, MAGENTA), (0.62, 1.00, BERNSTEIN))
    breadth = right - left
    for from_, to, color in parts:
        d.rounded_rectangle((left + int(breadth * from_) + gap // 2, top,
                             left + int(breadth * to) - gap // 2, bottom),
                            radius=int(r * 0.08), fill=(*color, 255))


BUILD_PLAN = FOLDER.parents[2] / "loop" / "instrument_bodies" / "steinway_d.lvinstbodyplan"
BRIGHT = (235, 235, 235, 255)


def noise_floor(cx: int, cy: int, r: int):
    """Umriss, Steg und Rippen des Steinway D aus dem Bauplan, in Pixel des Kreises
    (der Boden in 70 % des Durchmessers, mittig)."""
    plan = json.loads(BUILD_PLAN.read_text(encoding="utf-8"))
    contour = plan["plate"]["outline"]
    x0, x1 = min(p[0] for p in contour), max(p[0] for p in contour)
    y0, y1 = min(p[1] for p in contour), max(p[1] for p in contour)
    s = 2 * r * 0.70 / (y1 - y0)
    mx, my = (x0 + x1) / 2, (y0 + y1) / 2

    def t(p):
        return (cx + (p[0] - mx) * s, cy - (p[1] - my) * s)

    return contour, plan["bridges"][0]["line"], [rib["line"] for rib in plan["ribs"]], t


def glyph_build_plan(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Der Bauplan eines Resonanzbodens (Session 147, IC1 a, Fassung P1): der Umriss
    dunkel mit hellem Rand, jede dritte Rippe in Cyan, der Steg in Bernstein."""
    contour, bridge, ribs, t = noise_floor(cx, cy, r)
    pts = [t(p) for p in contour]
    d.polygon(pts, fill=(60, 66, 78, 255))
    d.line(pts + [pts[0]], fill=BRIGHT, width=14, joint="curve")
    for rib in ribs[1::3]:
        d.line([t(rib[0]), t(rib[-1])], fill=(*CYAN, 255), width=16)
    d.line([t(p) for p in bridge], fill=(*BERNSTEIN, 255), width=24, joint="curve")


def glyph_body(d: ImageDraw.ImageDraw, cx: int, cy: int, r: int) -> None:
    """Der gerechnete Koerper (Session 147, IC1 a, Fassung K1): derselbe Umriss mit
    einer Mode — die Baeuche wie sin(2πx)·sin(3πy) in Cyan und Magenta."""
    contour, _, _, t = noise_floor(cx, cy, r)
    x0, x1 = min(p[0] for p in contour), max(p[0] for p in contour)
    y0, y1 = min(p[1] for p in contour), max(p[1] for p in contour)

    def inner(x, y):
        inside = False
        for k in range(len(contour)):
            (ax, ay), (bx, by) = contour[k], contour[k - 1]
            if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
                inside = not inside
        return inside

    step = 0.025
    y = y0
    while y < y1:
        x = x0
        while x < x1:
            if inner(x + step / 2, y + step / 2):
                v = math.sin(2 * math.pi * (x - x0) / (x1 - x0)) * math.sin(3 * math.pi * (y - y0) / (y1 - y0))
                a, b = t((x, y + step)), t((x + step, y))
                d.rectangle((a[0], a[1], b[0] + 1, b[1] + 1), fill=(*(CYAN if v >= 0 else MAGENTA), 255))
            x += step
        y += step
    pts = [t(p) for p in contour]
    d.line(pts + [pts[0]], fill=BRIGHT, width=14, joint="curve")


def marker(icon: Image.Image, character=glyph_layers) -> Image.Image:
    """Das Icon ganz, unten rechts ein Kreis mit einem Zeichen — eine Familie:
    je Verwendung ein eigenes Zeichen im Kreis (Idee Patrik S89)."""
    out = square(icon, K)
    d = ImageDraw.Draw(out)
    r = int(K * 0.21)
    cx = cy = K - r - int(K * 0.02)
    d.ellipse((cx - r - 14, cy - r - 14, cx + r + 14, cy + r + 14), fill=(8, 9, 12, 255))
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=BRAND_BACKGROUND,
              outline=(235, 235, 235, 255), width=14)
    character(d, cx, cy, r)
    return out


def fan(icon: Image.Image) -> Image.Image:
    out = Image.new("RGBA", (K, K), (0, 0, 0, 0))
    part = square(icon, int(K * 0.6))
    step = (K - part.width) // 2
    for i in range(3):  # links oben -> rechts unten, alle voll farbig
        with_shadow(out, part, i * step, i * step, 16, 0.6)
    return out


def composition(icon: Image.Image) -> Image.Image:
    """Der Faecher, darueber ein Zeitstrahl mit Abspielmarke — das Datei-Icon
    fuer Kompositionen des Composers `.lvcomp` (Session 100, Entscheide Patrik:
    der Faecher, mit Zeitstrahl und Marke — die rote Marke bleibt auch klein
    als eigener Farbpunkt stehen und trennt das Icon vom Stapel)."""
    out = Image.new("RGBA", (K, K), (0, 0, 0, 0))
    band = int(K * 0.20)  # oben frei fuer den Zeitstrahl
    rise = K - band
    part = square(icon, int(rise * 0.62))
    sx = (K - part.width) // 2
    sy = (rise - part.height) // 2
    for i in range(3):  # links oben -> rechts unten, alle voll farbig
        with_shadow(out, part, i * sx, band + i * sy, 16, 0.6)
    d = ImageDraw.Draw(out)
    bright, rot = (235, 235, 235, 255), (255, 90, 70, 255)
    x0, x1, y = int(K * 0.04), int(K * 0.96), int(K * 0.10)
    d.line([(x0, y), (x1, y)], fill=bright, width=26)
    ticks = 8
    for i in range(ticks + 1):
        x = x0 + (x1 - x0) * i // ticks
        long_length = int(K * 0.075) if i % 2 == 0 else int(K * 0.045)
        d.line([(x, y), (x, y + long_length)], fill=bright, width=26)
    # die Abspielmarke: ein Dreieck ueber dem Strahl, ein Strich hindurch
    mx = x0 + (x1 - x0) * 3 // ticks
    r = int(K * 0.05)
    d.polygon([(mx - r, y - int(r * 1.9)), (mx + r, y - int(r * 1.9)), (mx, y - 6)], fill=rot)
    d.line([(mx, y), (mx, y + int(K * 0.10))], fill=rot, width=22)
    return out


def als_ico(image: Image.Image, name: str) -> None:
    levels = [image.resize((k, k), Image.LANCZOS) for k in SIZES]
    levels[-1].save(FOLDER / name, format="ICO", sizes=[(k, k) for k in SIZES],
                    append_images=levels[:-1])
    print(f"{name}: {len(SIZES)} sizes")


def main() -> int:
    icon = source()
    als_ico(batch(icon), "lumiviz_lvfx2.ico")
    als_ico(marker(icon), "lumiviz_marke.ico")
    als_ico(marker(icon, glyph_microphone), "lumiviz_karaoke.ico")
    als_ico(marker(icon, glyph_trail), "lumiviz_trail.ico")
    # Session 120: die Marke fuer die Dateiarten, die noch kein Icon hatten
    als_ico(marker(icon, glyph_loop), "lumiviz_lvloop.ico")
    als_ico(marker(icon, glyph_keys), "lumiviz_lvinst.ico")
    als_ico(marker(icon, glyph_contour), "lumiviz_lvcontour.ico")
    als_ico(marker(icon, glyph_store), "lumiviz_lvdata.ico")
    als_ico(marker(icon, glyph_fade), "lumiviz_lvfade.ico")
    als_ico(marker(icon, glyph_piece), "lumiviz_lvshape.ico")
    als_ico(marker(icon, glyph_muted), "lumiviz_lvmute.ico")
    als_ico(marker(icon, glyph_gradient), "lumiviz_grad.ico")
    # Session 124: Kits (.lvkit)
    als_ico(marker(icon, glyph_drum), "lumiviz_lvkit.ico")
    # Session 137: Akkorde (.lvchord)
    als_ico(marker(icon, glyph_chord_diagram), "lumiviz_lvchord.ico")
    # Session 147: Bauplan und Koerper eines Instruments (.lvinstbodyplan, .lvinstbody)
    als_ico(marker(icon, glyph_build_plan), "lumiviz_lvinstbodyplan.ico")
    als_ico(marker(icon, glyph_body), "lumiviz_lvinstbody.ico")
    # Session 167: Muster, Clip und Spur als Dateien (.lvpattern, .lvclip, .lvtrack)
    als_ico(marker(icon, glyph_pattern), "lumiviz_lvpattern.ico")
    als_ico(marker(icon, glyph_clip), "lumiviz_lvclip.ico")
    als_ico(marker(icon, glyph_lane), "lumiviz_lvtrack.ico")
    # Session 167: die Sammlungen der mitgelieferten Akkorde (.lvchords, nach I1 a)
    als_ico(marker(icon, glyph_chord_diagrams), "lumiviz_lvchords.ico")
    # Session 167: die Presets der klassischen Visualizer (.lvp, nach I1 a)
    als_ico(marker(icon, glyph_bars), "lumiviz_lvp.ico")
    als_ico(fan(icon), "lumiviz_faecher.ico")
    als_ico(composition(icon), "lumiviz_lvcomp.ico")
    # Das Icon der App (Session 100): dasselbe Bild wie `lumiviz.ico`, auf ein
    # Quadrat gesetzt und in den sieben ueblichen Stufen — so nimmt es der
    # Ressourcen-Compiler fuer die Exe (`projects/apps/LumiViz/main/LumiViz.rc`).
    als_ico(square(icon, K), "lumiviz_app.ico")
    return 0


if __name__ == "__main__":
    sys.exit(main())
