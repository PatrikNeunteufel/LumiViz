"""S311 (36-2): die Liste der Aufnahmen fuer `2026-12-26_S311_ziele_messung.cpp`.

    python ziele_liste.py <ordner "Klasse 3 - Bogen-Saite"> <liste.tsv>

Spalten: quelle, instrument, technik, staerke, saite, datei, von, bis (MIDI). von == bis: ein Ton je Datei, sonst ein Lauf.
Bei Iowa stehen Saite und Umfang im Dateinamen (der Umfang stimmt nicht immer, das Programm prueft an der Tonhoehe).
"""
import re
import sys
from pathlib import Path

W, ZIEL = Path(sys.argv[1]), Path(sys.argv[2])
STUFE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def midi(name):
    m = re.fullmatch(r"([A-G])([#b]?)(-?\d)", name)
    return 12 * (int(m[3]) + 1) + STUFE[m[1]] + {"#": 1, "b": -1, "": 0}[m[2]]


z = []
for d in sorted((W / "Iowa_MIS_Strings2012_stereo2496").rglob("*.aif")):
    t = d.name.removesuffix(".aif").removesuffix(".stereo").split(".")
    inst, technik = t[0].lower(), t[1]
    staerke = next(x for x in t if x in ("pp", "mf", "ff"))
    saite = next(x for x in t if x.startswith("sul"))[3:]
    toene = re.findall(r"[A-G]b?\d", t[-1])
    von, bis = midi(toene[0]), midi(toene[-1])
    z.append(("iowa", inst, technik, staerke, saite, d, von, bis))
NAMEN = {"Contrabass": ("bass", "GDAE"), "Violoncello": ("cello", "ADGC"), "Viola": ("viola", "ADGC"), "Violin": ("violin", "EADG")}
for ordner, (inst, saiten) in NAMEN.items():
    for d in sorted((W / "TinySOL_Strings" / ordner).rglob("*.wav")):
        t = d.stem.split("-")
        n = midi(t[2])
        m = re.fullmatch(r"(\d)c", t[4])
        z.append(("tinysol", inst, "arco", t[3], saiten[int(m[1]) - 1] if m and int(m[1]) <= 4 else "?", d, n, n))
tu = W / "TU-Note_Violin"
for zeile in (tu / "File_Lists/list_Single.txt").read_text(encoding="latin-1").splitlines()[1:]:
    t = zeile.split()
    if len(t) < 6:
        continue
    d = tu / "WAV/SingleSounds/BuK" / (t[0].replace("DPA", "BuK") + ".wav")
    if d.exists():
        z.append(("tunote", "violin", "arco", t[5], t[1], d, int(t[3]), int(t[3])))
    else:
        print("fehlt", d, file=sys.stderr)
ZIEL.write_text("\n".join("\t".join(str(x) for x in y) for y in z) + "\n", encoding="utf-8")
for q in ("iowa", "tinysol", "tunote"):
    print(q, sum(1 for y in z if y[0] == q))
