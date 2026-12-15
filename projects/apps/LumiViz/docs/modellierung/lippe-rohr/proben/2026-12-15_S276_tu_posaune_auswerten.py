"""ff - pp je Ton der TU-Posaune; dazu gewichtet nach den Toenen des Guilmant (Dauer je Taste)."""
import csv
import importlib.util
import statistics as st

from pathlib import Path

HIER = Path(__file__).resolve().parent
REPO = str(HIER.parents[6] / "asset/loop/guilmant_morceau_op88.py")
werte = {}
for z in csv.DictReader(open(HIER / "2026-12-15_S276_tu_posaune_pegel.tsv", encoding="utf-8"), delimiter="\t"):
    staerke = "ff" if "_ff_" in z["datei"] else "pp"
    werte.setdefault(int(z["midi"]), {})[staerke] = (float(z["L_max"]), float(z["L_dauer"]))
print("midi  ff_dauer  pp_dauer  diff_dauer  diff_max")
diff = {}
for m in sorted(werte):
    w = werte[m]
    if "ff" in w and "pp" in w:
        d = w["ff"][1] - w["pp"][1]
        diff[m] = d
        print(f"{m:4d}  {w['ff'][1]:7.1f}  {w['pp'][1]:7.1f}  {d:7.1f}  {w['ff'][0] - w['pp'][0]:7.1f}")
print(f"Median {st.median(diff.values()):.1f} dB, Bereich {min(diff.values()):.1f} … {max(diff.values()):.1f}")

spec = importlib.util.spec_from_file_location("g", REPO)
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
import sys
sys.path.insert(0, str(HIER.parents[6] / "asset/loop"))
from ganzes_stueck import tonhoehe  # noqa: E402

dauer = {}
for v in g.TAKTE.values():
    for a, d, toene, *_ in v["tb"]:
        for n in toene:
            dauer[tonhoehe(n)] = dauer.get(tonhoehe(n), 0) + d
gew = [(diff[m], d) for m, d in dauer.items() if m in diff]
summe = sum(d for _, d in gew)
mittel = sum(x * d for x, d in gew) / summe
print(f"Guilmant: Tasten {min(dauer)}–{max(dauer)}, gemessen {len(gew)} von {len(dauer)}; "
      f"nach Dauer gewichtetes Mittel ff-pp {mittel:.1f} dB")
fehlt = sorted(m for m in dauer if m not in diff)
print("ohne Messung:", fehlt)
