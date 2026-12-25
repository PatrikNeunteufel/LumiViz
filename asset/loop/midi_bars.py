"""Reads a standard MIDI file (format 0 or 1) and prints the notes per bar in the form of the whole pieces
(subplan GS-3, S255; decision GS6 a: a public domain Mutopia typeset is the basis of the pitches and durations,
checked bar by bar against the first edition). No third-party package — only the parts of the standard that a Mutopia
typeset uses (notes, tempo, time signature, running status, skipping SysEx and meta).

    python asset/loop/midi_bars.py <file.mid> <steps per quarter> [<pickup in quarters>] > <output.py>

Writes a Python module `BARS = {bar: dict(<voice>=[(beginning, duration, [tones]), ...], ped=[], dyn=[])}`; the
voices are named after the tracks (`spur1`, `spur2`, ...). Simultaneous tones of equal duration in one track become a
chord. Tones that reach beyond the bar stay in the bar of their start with full duration (as in the nocturne).
Bar 0 is the pickup, if one is given. Dynamics and pedal are missing in the MIDI of a Mutopia typeset (the
`Dynamic_performer` is removed there) — they come by hand from the first edition.
"""

import sys
from collections import defaultdict

# Names with b (the ragtimes are in flat keys); the MIDI knows no spelling, against the edition only the tone counts
NAMES = ["C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"]


def tone_name(midi):
    return f"{NAMES[midi % 12]}{midi // 12 - 1}"


def varlen(data, i):
    number_value = 0
    while True:
        b = data[i]
        i += 1
        number_value = (number_value << 7) | (b & 0x7F)
        if not b & 0x80:
            return number_value, i


def read_in(file_path):
    """-> (ticks per quarter, list of tracks with (start, end, pitch)), time signatures [(tick, numerator, denominator)]."""
    data = open(file_path, "rb").read()
    assert data[:4] == b"MThd"
    division = int.from_bytes(data[12:14], "big")
    assert not division & 0x8000, "SMPTE-Zeit nicht unterstuetzt"
    i, lane_list, bars = 14, [], []
    while i < len(data):
        kind, length = data[i:i + 4], int.from_bytes(data[i + 4:i + 8], "big")
        j, track_end = i + 8, i + 8 + length
        i = track_end
        if kind != b"MTrk":
            continue
        tick, status, open_, notes = 0, 0, {}, []
        while j < track_end:
            delta, j = varlen(data, j)
            tick += delta
            b = data[j]
            if b == 0xFF:
                type_ = data[j + 1]
                l, k = varlen(data, j + 2)
                if type_ == 0x58:
                    bars.append((tick, data[k], 2 ** data[k + 1]))
                j = k + l
                continue
            if b in (0xF0, 0xF7):
                l, k = varlen(data, j + 1)
                j = k + l
                continue
            if b & 0x80:
                status, j = b, j + 1
            high = status & 0xF0
            if high in (0x80, 0x90):
                rise, strength = data[j], data[j + 1]
                j += 2
                if high == 0x90 and strength > 0:
                    open_.setdefault((status & 0x0F, rise), []).append(tick)
                else:
                    starts = open_.get((status & 0x0F, rise))
                    if starts:
                        notes.append((starts.pop(0), tick, rise))
            elif high in (0xA0, 0xB0, 0xE0):
                j += 2
            elif high in (0xC0, 0xD0):
                j += 1
        if notes:
            lane_list.append(sorted(notes))
    return division, lane_list, bars


def count(x):
    return int(x) if abs(x - round(x)) < 1e-9 else round(x, 6)


def main():
    file_path, per_quarter = sys.argv[1], int(sys.argv[2])
    pickup_q = float(sys.argv[3]) if len(sys.argv) > 3 else 0.0
    division, lane_list, time_signatures = read_in(file_path)
    counter, denominator = (time_signatures[0][1], time_signatures[0][2]) if time_signatures else (4, 4)
    assert all((z, n) == (counter, denominator) for _, z, n in time_signatures), f"Taktwechsel: {time_signatures}"
    bar_q = counter * 4 / denominator
    bar_steps = bar_q * per_quarter
    step = division / per_quarter  # ticks per step
    offset = (bar_q - pickup_q) * per_quarter if pickup_q else 0.0
    bars = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
    for n, lane in enumerate(lane_list, 1):
        for start, end, rise in lane:
            s = start / step + offset
            t = int(s // bar_steps) + (0 if pickup_q else 1)
            if not pickup_q:
                s += bar_steps
            beginning = s - (s // bar_steps) * bar_steps
            bars[t][f"spur{n}"][(count(beginning), count((end - start) / step))].append(rise)
    print(f'"""Aus {file_path.replace(chr(92), "/").split("/")[-1]} read by midi_bars.py: {counter}/{denominator}, '
          f'{per_quarter} steps per quarter, pickup {pickup_q} quarters."""')
    print()
    print("BARS = {")
    for t in sorted(bars):
        field_list = []
        for voice in sorted(bars[t]):
            entries = ", ".join(f"({a}, {d}, {[tone_name(h) for h in sorted(hs)]})"
                                  for (a, d), hs in sorted(bars[t][voice].items()))
            field_list.append(f"{voice}=[{entries}]")
        print(f"    {t}: dict({', '.join(field_list)}, ped=[], dyn=[]),")
    print("}")


if __name__ == "__main__":
    main()
