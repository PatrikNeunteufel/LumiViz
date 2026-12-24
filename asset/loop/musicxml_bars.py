"""Reads MusicXML (`.musicxml`, `.xml` or `.mxl`) and prints the notes per bar in the form of the whole pieces
(subplan GS-5, S255; decision GS11 a: music recognition with Audiveris as a second reading beside the scan). Only the
standard library.

    python asset/loop/musicxml_bars.py <file> <steps per quarter> [<voice per staff: rh,lh>]

Writes like `midi_bars.py` a module `TAKTE = {takt: dict(<stimme>=[(anfang, dauer, [toene]), ...], ped=[],
dyn=[])}`. The voice is the staff (`staff` 1, 2, ... -> the names from the third argument). Bars by their
number in the file; a pickup (`implicit="yes"`) becomes bar 0. Simultaneous tones of equal duration in one staff
become a chord; tied notes (`tie`) are merged into one, also across the bar line (the note stays
in the bar of its start). Grace notes (`grace`) without a duration are printed as a comment with `# Vorschlag`, not as a
note — their time is settled when transcribing by hand (like VZ1 a / VZ2 a of the nocturne).
"""

import sys
import zipfile
import xml.etree.ElementTree as ET
from collections import defaultdict

ALTER = {-2: "bb", -1: "b", 0: "", 1: "#", 2: "##"}


def root_node(file_path):
    if file_path.lower().endswith(".mxl"):
        with zipfile.ZipFile(file_path) as z:
            container = ET.fromstring(z.read("META-INF/container.xml"))
            target_path = container.find(".//rootfile").get("full-path")
            return ET.fromstring(z.read(target_path))
    return ET.parse(file_path).getroot()


def tone_name(note):
    p = note.find("pitch")
    alter = int(float(p.findtext("alter", "0")))
    return f"{p.findtext('step')}{ALTER[alter]}{p.findtext('octave')}"


def count(x):
    return int(x) if abs(x - round(x)) < 1e-9 else round(x, 6)


def read_in(file_path, per_quarter, voices):
    root = root_node(file_path)
    bars = defaultdict(lambda: defaultdict(lambda: defaultdict(list)))
    grace_notes = defaultdict(list)
    open_ = {}  # (staff, tone) -> (bar, voice, start) of a tied note
    durations = {}  # (bar, voice, start, tone) -> duration in steps
    for part in root.findall("part"):
        division = 1
        bar_number = 0
        for measure in part.findall("measure"):
            implicit = measure.get("implicit") == "yes"
            t = 0 if (implicit and bar_number == 0) else (bar_number + 1 if bar_number or not implicit else 1)
            bar_number = t
            time = 0.0  # in steps from the start of the bar
            last_start = 0.0
            for e in measure:
                if e.tag == "attributes" and e.find("divisions") is not None:
                    division = int(e.findtext("divisions"))
                elif e.tag == "backup":
                    time -= int(e.findtext("duration")) / division * per_quarter
                elif e.tag == "forward":
                    time += int(e.findtext("duration")) / division * per_quarter
                elif e.tag == "note":
                    system = int(e.findtext("staff", "1"))
                    voice = voices[system - 1] if system <= len(voices) else f"system{system}"
                    if e.find("grace") is not None:
                        if e.find("pitch") is not None:
                            grace_notes[t].append((count(time), voice, tone_name(e)))
                        continue
                    duration = int(e.findtext("duration", "0")) / division * per_quarter
                    chord = e.find("chord") is not None
                    beginning = last_start if chord else time
                    if not chord:
                        last_start = time
                        time += duration
                    if e.find("rest") is not None:
                        continue
                    tone = tone_name(e)
                    ties = {x.get("type") for x in e.findall("tie")}
                    entry_key = (system, tone)
                    if "stop" in ties and entry_key in open_:
                        k = open_[entry_key]
                        durations[k] += duration
                        if "start" not in ties:
                            del open_[entry_key]
                        continue
                    k = (t, voice, beginning, tone)
                    durations[k] = durations.get(k, 0.0) + duration
                    if "start" in ties:
                        open_[entry_key] = k
    for (t, voice, beginning, tone), duration in durations.items():
        bars[t][voice][(count(beginning), count(duration))].append(tone)
    return bars, grace_notes


def main():
    file_path, per_quarter = sys.argv[1], int(sys.argv[2])
    voices = sys.argv[3].split(",") if len(sys.argv) > 3 else ["rh", "lh"]
    bars, grace_notes = read_in(file_path, per_quarter, voices)
    name = file_path.replace(chr(92), "/").split("/")[-1]
    print(f'"""Aus {name} read by musicxml_bars.py: {per_quarter} steps per quarter, staves {voices}."""')
    print()
    print("BARS = {")
    for t in sorted(bars):
        field_list = []
        for voice in sorted(bars[t]):
            entries = ", ".join(f"({a}, {d}, {sorted(hs)})" for (a, d), hs in sorted(bars[t][voice].items()))
            field_list.append(f"{voice}=[{entries}]")
        for place, voice, tone in grace_notes.get(t, []):
            print(f"    # Grace note bar {t} at {place} ({voice}): {tone}")
        print(f"    {t}: dict({', '.join(field_list)}, ped=[], dyn=[]),")
    print("}")


if __name__ == "__main__":
    main()
