"""Back projection of a transcription onto the scan (subplan GS-5, S255; GS11 a): draws the notes read from a
whole piece bar by bar where they should stand in the score image — the position from the staff lines, the time from
the time slots Audiveris found per bar. A head without a green box is a missing tone, a box
without a head a wrong reading. A cross-check against the score image, not against one's own reading.

    python asset/loop/check_image_bars.py <book.omr> <sheet> <data_module.py> <first bar of the page> <target folder>
        [<steps per quarter>] [<clef per staff: G,F>]

The data module carries `BARS` like `nocturne_op9_2.py` (per bar `rh`, `lh` = (start, duration, [tone names], ...));
tone names with spelling (`Fb5`, `Bbb4`), because the position follows the letter, not the sound. `rh` stands in the
upper, `lh` in the lower staff; an entry with a fifth field `"oben"` / `"unten"` stands in the other one. Per tone
a green box with the name is drawn, the images per system in three parts to `<target folder>/p<system>_<part>.png`.
Needs Pillow.
"""

import importlib.util
import io
import re
import sys
import zipfile
from fractions import Fraction

from PIL import Image, ImageDraw

STEPS = "CDEFGAB"
# Middle line per clef: (letter, octave)
CENTER = {"G": ("B", 4), "F": ("D", 3), "C": ("C", 4)}


def placement_of(tone, entry_key):
    """Position on the staff (0 = middle line, negative upwards) from the letter and the octave."""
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
    """Time in quarters from the start of the bar -> x in the image, linear between the time slots, at the end to the bar line."""
    left, right, duration, time_slots = batch
    t = Fraction(time).limit_denominator(96) / 4  # in whole notes like Audiveris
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
    ys = [line_y(l, x) for l in lines]  # top to bottom, positions -4, -2, 0, 2, 4
    center, half = ys[2], (ys[4] - ys[0]) / 8
    return center + placement * half


def clefs_of_page(book, nr):
    """Per staff-id the clefs with their position in x (G_CLEF, F_CLEF, C_CLEF -> G, F, C), ordered by x."""
    xml = zipfile.ZipFile(book).read(f"sheet#{nr}/sheet#{nr}.xml").decode("utf-8")
    all_ = {}
    for form, staff, x in re.findall(r'<clef [^>]*shape="([A-Z_]+)"[^>]*staff="(\d+)"[^>]*>\s*<bounds x="(\d+)"', xml):
        all_.setdefault(int(staff), []).append((int(x), form[0]))
    return {s: sorted(l) for s, l in all_.items()}


def clef_at(list_, x, default_value):
    """The clef that applies at `x`: the last one before it, otherwise the first of the staff."""
    if not list_:
        return default_value
    before = [f for xx, f in list_ if xx < x]
    return before[-1] if before else list_[0][1]


def noteheads_of_page(book, nr):
    """The recognized heads: (staff-id, position, x-center, y-center)."""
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
    loaded = []  # (bar, staff id, position, x, tone)
    staff_basis = 0
    for stack_list, staves in systems:
        staff_ids = (staff_basis + 1, staff_basis + 2)
        staff_basis += len(staves)
        top_y = min(min(p[1] for p in staves[0][0]), 99999)
        bottom_y = max(p[1] for p in staves[-1][-1])
        limits.append((top_y, bottom_y))
        for batch in stack_list:
            d.text((batch[0] + 6, top_y - 70), str(bar), fill=(0, 0, 230))
            # Onsets of the reading in order onto the time slots of Audiveris: its times are wrong in figures without
            # recognized rests, the position of the slots is right. By time if the numbers differ, noted in red.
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
                        # One position is half a line spacing; the mark is as high as a quarter of a line spacing, otherwise
                        # it also covers a head one position beside it (finding S255, bar 11).
                        quarter = (line_y(lines[4], x) - line_y(lines[0], x)) / 16
                        d.line((x - 26, y, x + 26, y), fill=(0, 190, 0), width=3)
                        d.rectangle((x - 26, y - quarter, x + 26, y + quarter), outline=(0, 140, 0), width=1)
                        d.text((x + 28, y - 8), tone, fill=(0, 140, 0))
                        loaded.append((bar, staff_ids[index], placement_of(tone, sl), x, tone, batch, y))
            bar += 1
    # Matching with the recognized heads: same position on the same staff, x within a head width and a bit
    # (displaced heads in intervals of a second). What remains is what only one of the two readings has.
    open_detected = list(detected)
    only_read = []
    for t, sid, placement, x, tone, batch, y in loaded:
        # in the same bar (stack), same position on the same staff; the nearest in x. In figures the x of the reading are
        # only approximate (time slots without recognized rests); the position is the test.
        matches = [k for k in open_detected if k[0] == sid and k[1] == placement and batch[0] - 10 <= k[2] <= batch[1] + 10]
        if matches:
            open_detected.remove(min(matches, key=lambda k: abs(k[2] - x)))
        else:
            only_read.append((t, tone, round(x), round(y)))
    # Bar of a recognized head: the system from the staff-id (two per system), the bar from the stacks in it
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
