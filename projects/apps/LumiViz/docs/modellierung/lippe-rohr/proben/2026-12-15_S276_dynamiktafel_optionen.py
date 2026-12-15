"""Optionen der Dynamiktafel gegen die Iowa-Messung je Taste (pp, mf), gewichtet nach den Toenen des Guilmant."""
import csv
import importlib.util
import sys

from pathlib import Path

P = Path(__file__).resolve().parent
L = P.parents[6]
sys.path.insert(0, f"{L}/asset/loop")
from ganzes_stueck import tonhoehe  # noqa: E402

iowa = {}
for z in csv.DictReader(open(f"{P}/2026-12-15_S276_iowa_posaune_pegel.tsv", encoding="utf-8"), delimiter="\t"):
    iowa.setdefault(int(z["midi"]), {})[z["staerke"]] = float(z["L_dauer"])
spec = importlib.util.spec_from_file_location("g", f"{L}/asset/loop/guilmant_morceau_op88.py")
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
dauer = {}
for v in g.TAKTE.values():
    for a, d, toene, *_ in v["tb"]:
        for n in toene:
            dauer[tonhoehe(n)] = dauer.get(tonhoehe(n), 0) + d


def gemessen(m):
    k = min(iowa, key=lambda q: abs(q - m))  # 34 -> 40, 73 -> 72
    w = iowa[k]
    return {"pp": w["pp"] - w["ff"], "mf": w["mf"] - w["ff"]}


def tafel_a(m):
    w = gemessen(m)
    return {"pp": w["pp"], "p": (w["pp"] + w["mf"]) / 2, "mf": w["mf"], "f": w["mf"] / 2, "ff": 0.0}


OPT = {
    "a je Taste (Iowa)": tafel_a,
    "b eine Tafel (Iowa-Mittel)": lambda m: {"pp": -23.1, "p": -16.1, "mf": -9.0, "f": -4.5, "ff": 0.0},
    "c TU-Spanne, mf-Lage Iowa": lambda m: {"pp": -32.1, "p": -22.3, "mf": -12.5, "f": -6.3, "ff": 0.0},
    "d Tafel des Fluegels (DY2 a)": lambda m: {"pp": -18.0, "p": -14.0, "mf": -8.0, "f": -4.0, "ff": 0.0},
}
summe = sum(dauer.values())
for name, f in OPT.items():
    fehler = {z: [] for z in ("pp", "mf")}
    for m, d in dauer.items():
        w, t = gemessen(m), f(m)
        for z in fehler:
            fehler[z].append((abs(t[z] - w[z]), d))
    teile = []
    for z, liste in fehler.items():
        mit = sum(x * d for x, d in liste) / summe
        teile.append(f"{z}: mittel {mit:.1f}, groesster {max(x for x, _ in liste):.1f} dB")
    print(f"{name:32s} " + "; ".join(teile))
print()
print("Tafel a je Taste (Tasten des Guilmant):")
for m in sorted(dauer):
    t = tafel_a(m)
    print(f"  {m}: " + ", ".join(f"{z} {t[z]:.1f}" for z in ("pp", "p", "mf", "f")))
