# S317 (36-5): die Moden einer .lvinstbody als Liste "f_Hz Q Masse_kg" fuer 2026-12-27_S316_wolf.cpp.
# Aufruf: python ..._koerper_liste.py <koerper.lvinstbody> <ziel.txt>
import json
import sys

body = json.load(open(sys.argv[1], encoding="utf-8"))
with open(sys.argv[2], "w", encoding="utf-8") as out:
    for m in body["modes"]:
        if m["bridge"][0]:
            out.write(f"{m['f']} {1 / m['eta']} {1 / m['bridge'][0] ** 2}\n")
