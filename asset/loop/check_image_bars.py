"""Rueckprojektion einer Uebertragung auf den Scan (Teilplan GS-5, S255; GS11 a): zeichnet die gelesenen Noten eines
ganzen Stuecks Takt fuer Takt dorthin, wo sie im Notenbild stehen muessten — die Lage aus den Notenlinien, die Zeit aus
den Zeitschlitzen, die Audiveris je Takt gefunden hat. Ein Kopf ohne gruenen Kasten ist ein fehlender Ton, ein Kasten
ohne Kopf eine falsche Lesung. Eine Gegenprobe gegen das Notenbild, nicht gegen die eigene Lesung.

    python asset/loop/check_image_bars.py <buch.omr> <sheet> <datenmodul.py> <erster takt der seite> <zielordner>
        [<schritte je viertel>] [<schluessel je system: G,F>]

Das Datenmodul traegt `TAKTE` wie `nocturne_op9_2.py` (je Takt `rh`, `lh` = (Anfang, Dauer, [Tonnamen], ...));
Tonnamen mit Schreibweise (`Fb5`, `Bbb4`), denn die Lage folgt dem Buchstaben, nicht dem Klang. `rh` steht im oberen,
`lh` im unteren System; ein Eintrag mit fuenftem Feld `"oben"` / `"unten"` steht im anderen. Gezeichnet wird je Ton
ein gruener Kasten mit dem Namen, die Bilder je System in drei Teilen nach `<zielordner>/p<system>_<teil>.png`.
Braucht Pillow.
"""

import importlib.util
import io
import re
import sys
import zipfile
from fractions import Fraction

from PIL import Image, ImageDraw

STEPS = "CDEFGAB"
# Mittellinie je Schluessel: (Buchstabe, Oktave)
CENTER = {"G": ("B", 4), "F": ("D", 3), "C": ("C", 4)}


def placement_of(tone, entry_key):
    """Lage auf dem System (0 = Mittellinie, negativ nach oben) aus dem Buchstaben und der Oktave."""
    letter = tone[0]
    octave = int(re.sub(r"^[A-G][b#]*", "", tone))
    mb, mo = CENTER[entry_key]
    velocity_level = STEPS.index(letter) + 7 * octave
    center = STEPS.index(mb) + 7 * mo
    return center - velocity_level


def line_y(points, x):
    for (x0, y0), (x1, y1) in zip(points, points[1:]):
        if x0 <= x <= x1:
            return y0 + (y1 - y0) * (x - x0) / (x1 - x0)
    return points[0][1] if x < points[0][0] else points[-1][1]


def read_page(book, nr):
    z = zipfile.ZipFile(book)
    image = Image.open(io.BytesIO(z.read(f"sheet#{nr}/BINARY.png"))).convert("RGB")
    xml = z.read(f"sheet#{nr}/sheet#{nr}.xml").decode("utf-8")
    systems = []
    for sm in re.finditer(r"<system id=\"\d+\"[^>]*>(.*?)</system>", xml, re.S):
        content = sm.group(1)
        batch = []
        for st in re.finditer(r'<stack id="\d+" left="(\d+)" right="(\d+)"[^>]*?duration="([\d/]+)"[^>]*>(.*?)</stack>',
                              content, re.S):
            left, right, duration = int(st.group(1)), int(st.group(2)), Fraction(st.group(3))
            time_slots = [(Fraction(t), left + int(x)) for x, t in
                        re.findall(r'<slot id="\d+" x-offset="(\d+)" time-offset="([\d/]+)"', st.group(4))]
            batch.append((left, right, duration, time_slots))
        staves = []
        for sf in re.finditer(r'<staff id="\d+"[^>]*>\s*<lines>(.*?)</lines>', content, re.S):
            lines = [[(float(x), float(y)) for x, y in re.findall(r'<point x="([\d.]+)" y="([\d.]+)"/>', l)]
                      for l in re.findall(r"<line [^>]*>(.*?)</line>", sf.group(1), re.S)]
            staves.append(lines)
        systems.append((batch, staves))
    return image, systems


def x_at_time(batch, time):
    """Zeit in Vierteln ab Taktbeginn -> x im Bild, linear zwischen den Zeitschlitzen, am Ende zum Taktstrich."""
    left, right, duration, time_slots = batch
    t = Fraction(time).limit_denominator(96) / 4  # in Ganzen wie Audiveris
    points = sorted(time_slots) + [(duration, right - 25)]
    if not time_slots:
        points = [(Fraction(0), left + 40), (duration, right - 25)]
    if t <= points[0][0]:
        return points[0][1]
    for (t0, x0), (t1, x1) in zip(points, points[1:]):
        if t0 <= t <= t1:
            return x0 + (x1 - x0) * float((t - t0) / (t1 - t0))
    return points[-1][1]


def y_of_placement(lines, x, placement):
    ys = [line_y(l, x) for l in lines]  # oben nach unten, Lagen -4, -2, 0, 2, 4
    center, half = ys[2], (ys[4] - ys[0]) / 8
    return center + placement * half


def clefs_of_page(book, nr):
    """Je staff-id die Schluessel mit ihrer Lage in x (G_CLEF, F_CLEF, C_CLEF -> G, F, C), nach x geordnet."""
    xml = zipfile.ZipFile(book).read(f"sheet#{nr}/sheet#{nr}.xml").decode("utf-8")
    all_ = {}
    for form, staff, x in re.findall(r'<clef [^>]*shape="([A-Z_]+)"[^>]*staff="(\d+)"[^>]*>\s*<bounds x="(\d+)"', xml):
        all_.setdefault(int(staff), []).append((int(x), form[0]))
    return {s: sorted(l) for s, l in all_.items()}


def clef_at(list_, x, default_value):
    """Der Schluessel, der an `x` gilt: der letzte davor, sonst der erste des Systems."""
    if not list_:
        return default_value
    before = [f for xx, f in list_ if xx < x]
    return before[-1] if before else list_[0][1]


def noteheads_of_page(book, nr):
    """Die erkannten Koepfe: (staff-id, lage, x-mitte, y-mitte)."""
    xml = zipfile.ZipFile(book).read(f"sheet#{nr}/sheet#{nr}.xml").decode("utf-8")
    return [(int(s), int(p), int(x) + int(w) / 2, int(y) + int(h) / 2) for p, s, x, y, w, h in re.findall(
        r'<head pitch="(-?\d+)" shape="[A-Z_]+"[^>]*staff="(\d+)"[^>]*>\s*<bounds x="(\d+)" y="(\d+)" w="(\d+)" h="(\d+)"',
        xml)]


def main():
    book, nr, module, first, target_path = sys.argv[1:6]
    per_quarter = int(sys.argv[6]) if len(sys.argv) > 6 else 4
    entry_key = (sys.argv[7] if len(sys.argv) > 7 else "G,F").split(",")
    spec = importlib.util.spec_from_file_location("daten", module)
    data = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(data)
    image, systems = read_page(book, nr)
    detected = noteheads_of_page(book, nr)
    clefs_per_staff = clefs_of_page(book, nr)
    d = ImageDraw.Draw(image)
    bar = int(first)
    limits = []
    loaded = []  # (takt, staff-id, lage, x, ton)
    staff_basis = 0
    for stack_list, staves in systems:
        staff_ids = (staff_basis + 1, staff_basis + 2)
        staff_basis += len(staves)
        top_y = min(min(p[1] for p in staves[0][0]), 99999)
        bottom_y = max(p[1] for p in staves[-1][-1])
        limits.append((top_y, bottom_y))
        for batch in stack_list:
            d.text((batch[0] + 6, top_y - 70), str(bar), fill=(0, 0, 230))
            # Einsaetze der Lesung der Reihe nach auf die Zeitschlitze von Audiveris: dessen Zeiten sind in Figuren ohne
            # erkannte Pausen falsch, die Lage der Schlitze stimmt. Bei ungleicher Zahl nach der Zeit, rot vermerkt.
            onsets = sorted({e[0] for s_, es in data.BARS.get(bar, {}).items() if s_ in ("rh", "lh") for e in es})
            slot_x = sorted(x for _, x in batch[3])
            by_order = len(onsets) == len(slot_x)
            if not by_order and onsets:
                d.text((batch[0] + 6, top_y - 45),
                       f"Einsaetze {len(onsets)} / Schlitze {len(slot_x)}", fill=(230, 0, 0))
            for voice, entries in data.BARS.get(bar, {}).items():
                if voice not in ("rh", "lh"):
                    continue
                for e in entries:
                    beginning, duration, tones = e[:3]
                    place = e[4] if len(e) > 4 else None
                    index = 0 if voice == "rh" else 1
                    if place == "oben":
                        index = 0
                    elif place == "unten":
                        index = 1
                    x = (slot_x[onsets.index(beginning)] if by_order
                         else x_at_time(batch, beginning / per_quarter))
                    for tone in tones:
                        lines = staves[index]
                        sl = clef_at(clefs_per_staff.get(staff_ids[index]), x, entry_key[index])
                        y = y_of_placement(lines, x, placement_of(tone, sl))
                        # Eine Lage ist eine halbe Linienweite; die Marke ist so hoch wie eine Viertellinie, sonst
                        # deckt sie auch einen Kopf eine Lage daneben (Befund S255, Takt 11).
                        quarter = (line_y(lines[4], x) - line_y(lines[0], x)) / 16
                        d.line((x - 26, y, x + 26, y), fill=(0, 190, 0), width=3)
                        d.rectangle((x - 26, y - quarter, x + 26, y + quarter), outline=(0, 140, 0), width=1)
                        d.text((x + 28, y - 8), tone, fill=(0, 140, 0))
                        loaded.append((bar, staff_ids[index], placement_of(tone, sl), x, tone, batch, y))
            bar += 1
    # Abgleich mit den erkannten Koepfen: gleiche Lage im selben System, x innerhalb einer Kopfbreite und etwas
    # (versetzte Koepfe in Sekunden). Uebrig bleibt, was nur eine der beiden Lesungen hat.
    open_detected = list(detected)
    only_read = []
    for t, sid, placement, x, tone, batch, y in loaded:
        # im selben Takt (Stapel), gleiche Lage im selben System; der naechste in x. Die x der Lesung stimmen in
        # Figuren nur ungefaehr (Zeitschlitze ohne erkannte Pausen), die Lage ist die Probe.
        matches = [k for k in open_detected if k[0] == sid and k[1] == placement and batch[0] - 10 <= k[2] <= batch[1] + 10]
        if matches:
            open_detected.remove(min(matches, key=lambda k: abs(k[2] - x)))
        else:
            only_read.append((t, tone, round(x), round(y)))
    # Takt eines erkannten Kopfs: das System aus der staff-id (zwei je System), der Takt aus den Stapeln darin
    first_bar_per_system, t0 = [], int(first)
    for stack_list, _ in systems:
        first_bar_per_system.append(t0)
        t0 += len(stack_list)
    only_detected = []
    for sid, placement, x, y in open_detected:
        i_sys = (sid - 1) // 2
        t_ = None
        if i_sys < len(systems):
            for k, batch in enumerate(systems[i_sys][0]):
                if batch[0] <= x <= batch[1]:
                    t_ = first_bar_per_system[i_sys] + k
        only_detected.append((t_, sid, placement, round(x), round(y)))
        d.ellipse((x - 20, y - 16, x + 20, y + 16), outline=(230, 0, 0), width=3)
    for t, tone, x, y in only_read:
        print(f"reading only: bar {t} {tone} x={x} y={y}")
    for t, sid, placement, x, y in only_detected:
        print(f"detected only: bar {t} System {sid} placement {placement} x={x} y={y}")
    print(f"read {len(loaded)}, detected {len(detected)}, reading only {len(only_read)}, detected only {len(only_detected)}")
    for i, (a, b) in enumerate(limits, 1):
        part = image.crop((0, int(a) - 160, image.size[0], int(b) + 160))
        W = part.size[0]
        for j, (x0, x1) in enumerate([(0.04, 0.38), (0.34, 0.68), (0.64, 0.98)], 1):
            part.crop((int(x0 * W), 0, int(x1 * W), part.size[1])).save(f"{target_path}/p{i}_{j}.png")
    print("Bars", first, "to", bar - 1)


if __name__ == "__main__":
    main()
