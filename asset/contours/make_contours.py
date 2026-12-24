"""Die mitgelieferten Formen schreiben (Klang aus einer Form, Stufe 19a, Session 120).

Aufruf (normales Python, ohne weitere Pakete):

    python asset/contours/make_contours.py

Schreibt neben dieses Skript je Form eine `.lvcontour` (Fassung 1, das Format
aus `projects/apps/LumiViz/include/shape/Kontur.hpp`). Die Koordinaten sind die
der Zeichnung: y nach unten, eine Flaeche von rund 200 mal 200.

Wer eine Form dazulegt, traegt sie hier ein und stellt im Test die Zahl nach
(`test_ShapeKontur.cpp`).
"""
import json
import math
import pathlib

FOLDER = pathlib.Path(__file__).parent
KAPPA = 0.5522847498307936  # ein Viertelkreis als kubische Kurve
COLORS = ["#00e5ff", "#ff4fa3", "#ffb020", "#7f77dd"]


def z(number_value):
    """Eine Zahl kurz: drei Stellen hinter dem Komma, ohne ueberfluessige Nullen."""
    text = f"{round(number_value, 3):.3f}".rstrip("0").rstrip(".")
    return "0" if text in ("-0", "") else text


def polygon(points):
    parts = [f"M {z(points[0][0])} {z(points[0][1])}"]
    parts += [f"L {z(x)} {z(y)}" for x, y in points[1:]]
    parts.append(f"L {z(points[0][0])} {z(points[0][1])} Z")
    return " ".join(parts)


def circle(cx, cy, r):
    k = KAPPA * r
    pieces = [
        (cx + r, cy + k, cx + k, cy + r, cx, cy + r),
        (cx - k, cy + r, cx - r, cy + k, cx - r, cy),
        (cx - r, cy - k, cx - k, cy - r, cx, cy - r),
        (cx + k, cy - r, cx + r, cy - k, cx + r, cy),
    ]
    parts = [f"M {z(cx + r)} {z(cy)}"]
    parts += ["C " + " ".join(z(w) for w in s) for s in pieces]
    parts.append("Z")
    return " ".join(parts)


def star(cx, cy, outer, inner, tips=5):
    points = []
    for i in range(2 * tips):
        angle_value = -math.pi / 2 + i * math.pi / tips
        r = outer if i % 2 == 0 else inner
        points.append((cx + r * math.cos(angle_value), cy + r * math.sin(angle_value)))
    return polygon(points)


def heart(cx, cy, image_size):
    """Vier Kurven; die Vorlage ist auf eine Breite von 88 und eine Hoehe von 108 gezeichnet."""
    f = image_size / 108.0
    template_value = [
        (100, 28, 56, 24, 56, 58),
        (56, 90, 100, 104, 100, 132),
        (100, 104, 144, 90, 144, 58),
        (144, 24, 100, 28, 100, 60),
    ]
    def p(x, y):
        return z(cx + (x - 100) * f), z(cy + (y - 78) * f)
    parts = ["M {} {}".format(*p(100, 60))]
    for x1, y1, x2, y2, x, y in template_value:
        parts.append("C {} {} {} {} {} {}".format(*p(x1, y1), *p(x2, y2), *p(x, y)))
    parts.append("Z")
    return " ".join(parts)


def smooth(points):
    """Ein geschlossener, glatter Pfad durch die Punkte: Catmull-Rom als kubische Kurven."""
    n = len(points)
    parts = [f"M {z(points[0][0])} {z(points[0][1])}"]
    for i in range(n):
        p0, p1, p2, p3 = points[i - 1], points[i], points[(i + 1) % n], points[(i + 2) % n]
        c1 = (p1[0] + (p2[0] - p0[0]) / 6, p1[1] + (p2[1] - p0[1]) / 6)
        c2 = (p2[0] - (p3[0] - p1[0]) / 6, p2[1] - (p3[1] - p1[1]) / 6)
        parts.append("C " + " ".join(z(w) for w in (*c1, *c2, *p2)))
    parts.append("Z")
    return " ".join(parts)


def ellipse(cx, cy, rx, ry, rotation=0.0, steps=24):
    c, s = math.cos(math.radians(rotation)), math.sin(math.radians(rotation))
    points = []
    for i in range(steps):
        w = 2 * math.pi * i / steps
        x, y = rx * math.cos(w), ry * math.sin(w)
        points.append((cx + x * c - y * s, cy + x * s + y * c))
    return smooth(points)


def bow(cx, cy, r, from_, to, steps):
    """Punkte auf einem Kreisbogen, Winkel in Grad (y nach unten), beide Enden eingeschlossen."""
    return [
        (cx + r * math.cos(math.radians(from_ + (to - from_) * i / steps)),
         cy + r * math.sin(math.radians(from_ + (to - from_) * i / steps)))
        for i in range(steps + 1)
    ]


def moon(cx, cy, r):
    """Eine Sichel: aussen ein Halbkreis nach links, innen ein flacherer Bogen zurueck."""
    outer = bow(cx, cy, r, -70, -290, 22)
    # der innere Bogen: ein groesserer Kreis rechts, der durch beide Spitzen geht
    a, b = outer[0], outer[-1]
    half = abs(b[1] - a[1]) / 2
    mx = cx + r * 0.62
    ri = math.hypot(a[0] - mx, half)
    w = math.degrees(math.atan2(half, a[0] - mx))
    inner = bow(mx, cy, ri, w, 360 - w, 16)[1:-1]  # von der unteren Spitze ueber links zur oberen
    return polygon(outer + inner)


def drop(cx, cy, r):
    return smooth([(cx, cy - 2.1 * r)] + bow(cx, cy, r, -25, 205, 10))


def blitz():
    return polygon([(122, 14), (52, 112), (96, 112), (72, 188), (152, 82), (106, 82), (138, 14)])


def note():
    """Eine Achtelnote als ein Umriss: Kopf, Hals, Faehnchen."""
    cx, cy, rx, ry = 74, 152, 30, 21
    left = 96  # linke Kante des Halses, rechte = cx + rx
    w0 = math.degrees(math.acos((left - cx) / rx))  # hier trifft der Hals den Kopf oben
    header = [(cx + rx * math.cos(math.radians(w)), cy + ry * math.sin(math.radians(w)))
            for w in [i * (360 - w0) / 20 for i in range(21)]]  # von rechts unten herum bis an den Hals
    right = cx + rx
    parts = [f"M {z(header[0][0])} {z(header[0][1])}"]
    parts += [f"L {z(x)} {z(y)}" for x, y in header[1:]]
    parts += [f"L {z(left)} 26", f"L {z(right)} 26",
              f"C {z(right + 6)} 52 {z(right + 44)} 62 {z(right + 36)} 112",
              f"C {z(right + 30)} 86 {z(right + 18)} 74 {z(right)} 70",
              f"L {z(header[0][0])} {z(header[0][1])} Z"]
    return " ".join(parts)


def flower(cx, cy, r, petals=5):
    points = []
    for i in range(petals * 4):
        w = -math.pi / 2 + 2 * math.pi * i / (petals * 4)
        rr = r * (0.62 + 0.38 * math.cos(petals * (w + math.pi / 2)))
        points.append((cx + rr * math.cos(w), cy + rr * math.sin(w)))
    return smooth(points)


def gear(cx, cy, outer, inner, teeth=10):
    points = []
    part = 2 * math.pi / teeth
    for i in range(teeth):
        w = -math.pi / 2 + i * part
        for share, r in ((-0.30, inner), (-0.18, outer), (0.18, outer), (0.30, inner)):
            points.append((cx + r * math.cos(w + share * part), cy + r * math.sin(w + share * part)))
    return polygon(points)


def cross(cx, cy, arm, breadth):
    a, b = arm, breadth / 2
    return polygon([(cx - b, cy - a), (cx + b, cy - a), (cx + b, cy - b), (cx + a, cy - b), (cx + a, cy + b),
                    (cx + b, cy + b), (cx + b, cy + a), (cx - b, cy + a), (cx - b, cy + b), (cx - a, cy + b),
                    (cx - a, cy - b), (cx - b, cy - b)])


def house():
    return polygon([(100, 22), (128, 46), (128, 30), (146, 30), (146, 62), (178, 92), (156, 92), (156, 178),
                    (44, 178), (44, 92), (22, 92)])


def infinity(cx, cy, a):
    """Die Lemniskate, als Acht gezeichnet: der Pfad kreuzt sich in der Mitte."""
    points = []
    for i in range(24):
        t = 2 * math.pi * i / 24
        n = 1 + math.sin(t) ** 2
        points.append((cx + a * math.cos(t) / n, cy + a * math.sin(t) * math.cos(t) / n))
    return smooth(points)


def cat(cx, cy, r):
    """Ein runder Kopf mit zwei spitzen Ohren."""
    points = []
    for i in range(36):
        w = i * 10
        # die Ohren: je eine Spitze ueber einem Bogen von 30 Grad (220 bis 250, 290 bis 320)
        if w in (240, 300):
            continue
        if w in (230, 310):
            peak = 238 if w == 230 else 302
            points.append((cx + 1.5 * r * math.cos(math.radians(peak)), cy + 1.5 * r * math.sin(math.radians(peak))))
            continue
        points.append((cx + r * math.cos(math.radians(w)), cy + r * math.sin(math.radians(w))))
    return polygon(points)


def mouth(cx, cy, r):
    """Ein laechelnder Mund: unten ein Bogen, oben ein flacherer zurueck."""
    bottom = bow(cx, cy, r, 20, 160, 14)
    top = bow(cx, cy - r * 0.55, r * 1.25, 150, 30, 12)[1:-1]
    return polygon(bottom + top)


def yin_wave(cx, cy, r):
    """Die dunkle Haelfte des Yin-Yang: grosser Halbkreis links, zwei kleine Halbkreise in der Mitte."""
    large = bow(cx, cy, r, -90, -270, 18)                  # oben ueber links nach unten
    bottom = bow(cx, cy + r / 2, r / 2, 90, -90, 9)[1:]     # unten: kleiner Halbkreis rechts herum nach oben
    top = bow(cx, cy - r / 2, r / 2, 90, 270, 9)[1:-1]    # oben: kleiner Halbkreis links herum
    return smooth(large + bottom + top)


def drawing(title, contours, usage="layers", jumps="listOrder"):
    return {
        "format": "lumiviz-contour",
        "version": 1,
        "title": title,
        "useAs": usage,
        "jumps": jumps,
        "nextId": len(contours) + 1,
        "contours": [
            {"id": i + 1, "name": name, "color": COLORS[i % len(COLORS)], "selected": True, "path": file_path}
            for i, (name, file_path) in enumerate(contours)
        ],
        "bridges": [],
        "source": {"kind": "drawn", "file": "", "settings": {}},
    }


SHAPES = {
    "circle": drawing("Circle", [("Circle", circle(100, 100, 80))]),
    "square": drawing("Square", [("Square", polygon([(30, 30), (170, 30), (170, 170), (30, 170)]))]),
    "triangle": drawing("Triangle", [("Triangle", polygon([(100, 24), (176, 160), (24, 160)]))]),
    "star": drawing("Star", [("Star", star(100, 104, 86, 36))]),
    "heart": drawing("Heart", [("Heart", heart(100, 100, 160))]),
    "heart_and_star": drawing(
        "Heart and star", [("Heart", heart(100, 100, 140)), ("Star", star(290, 102, 80, 33))], usage="onePath"
    ),
    # --- S123: vierzehn weitere, zehn mit einer Kontur und vier mit mehreren
    "moon": drawing("Moon", [("Moon", moon(100, 100, 82))]),
    "drop": drawing("Drop", [("Drop", drop(100, 120, 58))]),
    "bolt": drawing("Bolt", [("Bolt", blitz())]),
    "note": drawing("Note", [("Note", note())]),
    "flower": drawing("Flower", [("Flower", flower(100, 100, 86))]),
    "gear": drawing("Gear", [("Gear", gear(100, 100, 84, 64))]),
    "cross": drawing("Cross", [("Cross", cross(100, 100, 80, 46))]),
    "house": drawing("House", [("House", house())]),
    "infinity": drawing("Infinity", [("Infinity", infinity(100, 100, 90))]),
    "cat": drawing("Cat", [("Cat", cat(100, 112, 62))]),
    "smiley": drawing("Smiley", [
        ("Face", circle(100, 100, 84)),
        ("Left eye", ellipse(72, 76, 10, 15)),
        ("Right eye", ellipse(128, 76, 10, 15)),
        ("Mouth", mouth(100, 108, 48)),
    ]),
    "yin_yang": drawing("Yin and yang", [
        ("Circle", circle(100, 100, 84)),
        ("Wave", yin_wave(100, 100, 84)),
        ("Dot 1", circle(100, 58, 12)),
        ("Dot 2", circle(100, 142, 12)),
    ], usage="onePath", jumps="shortest"),
    "rings": drawing("Rings", [
        (f"Ring {i + 1}", circle(x, y, 42)) for i, (x, y) in enumerate([(56, 80), (152, 80), (248, 80), (104, 126), (200, 126)])
    ], usage="onePath", jumps="shortest"),
    "atom": drawing("Atom", [
        ("Core", circle(100, 100, 14)),
        ("Orbit 1", ellipse(100, 100, 90, 32, 0)),
        ("Orbit 2", ellipse(100, 100, 90, 32, 60)),
        ("Orbit 3", ellipse(100, 100, 90, 32, 120)),
    ]),
}

if __name__ == "__main__":
    for name, content in SHAPES.items():
        (FOLDER / f"{name}.lvcontour").write_text(json.dumps(content, indent=4) + "\n", encoding="utf-8")
        print(f"{name}.lvcontour: {len(content['contours'])} contour(s)")
