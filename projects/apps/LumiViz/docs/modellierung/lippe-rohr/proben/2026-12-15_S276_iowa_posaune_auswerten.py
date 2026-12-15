"""Iowa pp / mf / ff je Taste gegen TU pp / ff; Lage von mf zwischen pp und ff; Mittel ueber die Toene des Guilmant
(nach Dauer gewichtet).

    python iowa_auswerten.py <iowa_pegel.tsv> <tu_pegel.tsv> <guilmant_morceau_op88.py> <asset/loop>
"""
import csv
import importlib.util
import statistics as st
import sys

iowa_tsv, tu_tsv, guilmant, loop = sys.argv[1:5]
sys.path.insert(0, loop)
from ganzes_stueck import tonhoehe  # noqa: E402

iowa = {}
for z in csv.DictReader(open(iowa_tsv, encoding="utf-8"), delimiter="\t"):
    iowa.setdefault(int(z["midi"]), {})[z["staerke"]] = float(z["L_dauer"])
tu = {}
for z in csv.DictReader(open(tu_tsv, encoding="utf-8"), delimiter="\t"):
    tu.setdefault(int(z["midi"]), {})["ff" if "_ff_" in z["datei"] else "pp"] = float(z["L_dauer"])

spec = importlib.util.spec_from_file_location("g", guilmant)
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
dauer = {}
for v in g.TAKTE.values():
    for a, d, toene, *_ in v["tb"]:
        for n in toene:
            dauer[tonhoehe(n)] = dauer.get(tonhoehe(n), 0) + d

print("Taste  Iowa ff-mf  ff-pp  Lage mf (0=pp,1=ff)  TU ff-pp  Guilmant-Dauer")
reihen = []
for m in sorted(iowa):
    w = iowa[m]
    if not all(k in w for k in ("pp", "mf", "ff")):
        continue
    fm, fp = w["ff"] - w["mf"], w["ff"] - w["pp"]
    lage = (w["mf"] - w["pp"]) / fp
    t = tu.get(m, {})
    tp = t["ff"] - t["pp"] if "ff" in t and "pp" in t else float("nan")
    reihen.append((m, fm, fp, lage, tp, dauer.get(m, 0)))
    print(f"{m:5d}  {fm:9.1f}  {fp:6.1f}  {lage:6.2f}  {tp:8.1f}  {dauer.get(m, 0):6g}")


def mittel(spalte, nur_stueck=True):
    werte = [(r[spalte], r[5]) for r in reihen if r[spalte] == r[spalte] and (r[5] > 0 or not nur_stueck)]
    return sum(x * w for x, w in werte) / sum(w for _, w in werte)


print(f"Median ueber alle Tasten: ff-mf {st.median(r[1] for r in reihen):.1f}, ff-pp {st.median(r[2] for r in reihen):.1f}, "
      f"Lage mf {st.median(r[3] for r in reihen):.2f}")
print(f"Guilmant (nach Dauer, Tasten mit Iowa-Messung {sum(1 for r in reihen if r[5] > 0)} von {len(dauer)}): "
      f"ff-mf {mittel(1):.1f}, ff-pp {mittel(2):.1f}, Lage mf {mittel(3):.2f}, TU ff-pp {mittel(4):.1f}")
print("Tasten des Guilmant ohne Iowa:", sorted(m for m in dauer if m not in {r[0] for r in reihen}))
