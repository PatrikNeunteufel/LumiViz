"""S314 (36-4): die Eintraege von `umlauf_saiten.exe <saite> bound <lagen> <grad> <ordner>` zu einer Tafel zusammenfuehren.

Aufruf: python 2026-12-27_S314_umlauf_tafel.py <ordner> <ziel.json>
Bricht ab, wenn eine Saite fehlt, der Umfang nicht BO9 a entspricht oder eine Saite UL2 a nicht haelt.
"""
import json
import pathlib
import sys

# BO9 a: Umfang plus einen Halbton
LAGEN = {"violin": (("G", 25), ("D", 25), ("A", 25), ("E", 30)), "viola": (("C", 25), ("G", 25), ("D", 25), ("A", 28)),
         "cello": (("C", 25), ("G", 25), ("D", 25), ("A", 28)), "bass": (("E", 25), ("A", 25), ("D", 25), ("G", 30))}

ordner, ziel = map(pathlib.Path, sys.argv[1:3])
instrumente, fehler = {}, []
for instrument, saiten in LAGEN.items():
    strings, tafel = [], []
    for course, (saite, lagen) in enumerate(saiten):
        name = f"{instrument}_{saite}"
        datei = ordner / f"{name}.json"
        if not datei.exists():
            fehler.append(f"{name}: fehlt")
            continue
        d = json.loads(datei.read_text(encoding="utf-8"))
        eintrag = d.pop("entry")
        if d["positions"] != lagen or eintrag["course"] != course:
            fehler.append(f"{name}: {d['positions']} Lagen, Chor {eintrag['course']}, erwartet {lagen} und {course}")
        if not d["holds"]:
            fehler.append(f"{name}: haelt UL2 a nicht")
        print(f"{name:9} Grad {eintrag['degree']}, {lagen} Lagen, {len(eintrag['series']):2} Biquads, "
              f"{d['centForeign']:.3f} Cent, Abklingen {d['decayForeign']:.1f} %, {d['seconds']} s")
        del d["holds"], d["seconds"]
        strings.append(d)
        tafel.append(eintrag)
    instrumente[instrument] = {"strings": strings, "loopFilterTable": tafel}
if fehler:
    sys.exit("\n".join(fehler))
text = json.dumps({"format": 1, "written by": "bogen-saite/proben/2026-12-27_S314_umlauf_tafel.py (36-4, BO9 a) - do not edit by hand",
                   "instruments": instrumente}, indent=1, ensure_ascii=False)
ziel.write_bytes((text + "\n").encode("utf-8"))
print(f"geschrieben: {ziel} ({ziel.stat().st_size // 1024} KB)")
