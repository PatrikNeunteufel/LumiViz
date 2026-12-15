"""DT2 a (S276): die Dynamiktafel der Posaune je Taste aus der Iowa-Messung — pp und mf relativ zu ff an derselben
Taste, je ueber die gemessenen Tasten im Abstand bis 2 gemittelt (fuenf Nachbartasten), ff = 0; p in dB in der Mitte
zwischen pp und mf, f in der Mitte zwischen mf und ff. Tasten ausserhalb der Messung (40–72) nehmen die naechste
gemessene. Gibt die Tafel als Python-Text fuer `make_ganze_stuecke.py` aus (alle spielbaren Tasten 34, 41–74, NT1 a).

    python 2026-12-15_S276_dynamiktafel_posaune.py
"""
import csv
from pathlib import Path

HIER = Path(__file__).resolve().parent
TASTEN = [34] + list(range(41, 75))

w = {}
for z in csv.DictReader(open(HIER / "2026-12-15_S276_iowa_posaune_pegel.tsv", encoding="utf-8"), delimiter="\t"):
    w.setdefault(int(z["midi"]), {})[z["staerke"]] = float(z["L_dauer"])
gemessen = sorted(k for k in w if all(s in w[k] for s in ("pp", "mf", "ff")))


def geglaettet(stufe, k):
    nah = [w[q][stufe] - w[q]["ff"] for q in gemessen if abs(q - k) <= 2]
    return sum(nah) / len(nah)


zeilen = []
for t in TASTEN:
    k = min(gemessen, key=lambda q: abs(q - t))
    pp, mf = geglaettet("pp", k), geglaettet("mf", k)
    tafel = {"pp": pp, "p": (pp + mf) / 2, "mf": mf, "f": mf / 2, "ff": 0.0}
    zeilen.append(f"    {t}: {{" + ", ".join(f'"{z}": {round(v, 1)}' for z, v in tafel.items()) + "},")
print("STUFEN_POSAUNE = {\n" + "\n".join(zeilen) + "\n}")
