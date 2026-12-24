"""Liest MusicXML (`.musicxml`, `.xml` oder `.mxl`) und gibt die Noten je Takt in der Form der ganzen Stuecke aus
(Teilplan GS-5, S255; Entscheid GS11 a: Notenerkennung mit Audiveris als zweite Lesung neben dem Scan). Nur die
Standardbibliothek.

    python asset/loop/musicxml_bars.py <datei> <schritte je Viertel> [<stimme je Notensystem: rh,lh>]

Schreibt wie `midi_bars.py` ein Modul `TAKTE = {takt: dict(<stimme>=[(anfang, dauer, [toene]), ...], ped=[],
dyn=[])}`. Die Stimme ist das Notensystem (`staff` 1, 2, ... -> die Namen aus dem dritten Argument). Takte nach ihrer
Zahl in der Datei; ein Auftakt (`implicit="yes"`) wird Takt 0. Gleichzeitige Toene gleicher Dauer in einem System
werden ein Akkord; uebergebundene Noten (`tie`) zu einer zusammengezogen, auch ueber den Taktstrich (die Note bleibt
im Takt ihres Anfangs). Vorschlaege (`grace`) ohne Dauer werden mit `# Vorschlag` als Kommentar ausgegeben, nicht als
Note — ihre Zeit regelt die Uebertragung von Hand (wie VZ1 a / VZ2 a der Nocturne).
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
    open_ = {}  # (system, ton) -> (takt, stimme, anfang) einer uebergebundenen Note
    durations = {}  # (takt, stimme, anfang, ton) -> Dauer in Schritten
    for part in root.findall("part"):
        division = 1
        bar_number = 0
        for measure in part.findall("measure"):
            implicit = measure.get("implicit") == "yes"
            t = 0 if (implicit and bar_number == 0) else (bar_number + 1 if bar_number or not implicit else 1)
            bar_number = t
            time = 0.0  # in Schritten ab Taktbeginn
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
