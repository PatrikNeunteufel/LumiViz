"""S325 (37-1): the list of recordings for ../../bogen-saite/proben/2026-12-26_S311_ziele_messung.cpp.

    python 2026-12-30_S325_ziele_liste.py <folder "Klasse 8 - Rohrblatt"> <list.tsv>

Columns: source, instrument, technique, dynamic, variant (n without, v with vibrato, - not stated), file, from, to (MIDI, sounding).
from == to: one note per file, otherwise a chromatic run. VCSL names its notes one octave too low.
"""
import re
import sys
from pathlib import Path

W, OUT = Path(sys.argv[1]), Path(sys.argv[2])
VCSL_OFFSET = 12  # its names count the octaves one too low: measured, all 23 notes within 1 cent
STEP = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def midi(name):
    m = re.fullmatch(r"([A-G])([#b]?)(-?\d)", name)
    return 12 * (int(m[3]) + 1) + STEP[m[1]] + {"#": 1, "b": -1, "": 0}[m[2]]


rows = []
IOWA = {"BbClarinet": "clarinet", "SopranoSax": "soprano", "AltoSax": "alto", "Oboe": "oboe", "Bassoon": "bassoon"}
for folder, inst in IOWA.items():
    for d in sorted((W / "Iowa_MIS_Woodwinds_pre2012" / folder).glob("*.aiff")):
        t = d.stem.split(".")
        dyn = next(x for x in t if x in ("pp", "mf", "ff"))
        variant = "v" if "Vib" in t or inst == "bassoon" else "n" if "NoVib" in t else "-"
        notes = re.findall(r"[A-G][b#]?\d", t[-1])
        rows.append(("iowa", inst, "arco", dyn, variant, d, midi(notes[0]), midi(notes[-1])))
TINY = {"ClBb": "clarinet", "ASax": "alto", "Ob": "oboe", "Bn": "bassoon"}
for d in sorted((W / "TinySOL").rglob("*.wav")):
    t = d.stem.split("-")
    if t[0] in TINY:
        n = midi(t[2])
        rows.append(("tinysol", TINY[t[0]], "arco", t[3], "-", d, n, n))
for d in sorted((W / "VCSL_TenorSaxophone").rglob("*.wav")):
    m = re.search(r"_([A-G]#?\d)_(vl\d|var\d)(?:_rr\d)?$", d.stem)  # with vibrato: one take per note, "var" is no dynamic
    if m and d.parent.name in ("Non-Vibrato", "Vibrato"):
        n = midi(m[1]) + VCSL_OFFSET
        rows.append(("vcsl", "tenor", "arco", m[2], "n" if d.parent.name == "Non-Vibrato" else "v", d, n, n))
    elif d.parent.name in ("Non-Vibrato", "Vibrato"):
        print("name not read:", d.name, file=sys.stderr)
OUT.write_text("\n".join("\t".join(str(x) for x in r) for r in rows) + "\n", encoding="utf-8")
for q in ("iowa", "tinysol", "vcsl"):
    print(q, sum(r[0] == q for r in rows))
