"""AR3-1 a (S276): die Dynamiktafel der Trompete je Taste aus der TU-Messung (`2026-12-15_S276_tu_trompete_pegel.tsv`,
Trompete modern, pp und ff je Ton) — der Abstand ff − pp an derselben Taste, ueber die gemessenen Tasten im Abstand bis 2
gemittelt (fuenf Nachbartasten, wie DT2 a); ff = 0, pp = −Abstand, mf bei 0,61 des Wegs pp → ff (die Lage des mf an der
Iowa-Posaune, DT1 a — die Iowa-Trompete taugt dafuer nicht, `2026-12-15_S276_trompete_dynamik.md`), p in dB in der Mitte
zwischen pp und mf, f in der Mitte zwischen mf und ff. Gemessen sind die Tasten 54–89; alle spielbaren Tasten der
Trompete 54–82 (LR22 a) liegen darin. Gibt die Tafel als Python-Text fuer `make_ganze_stuecke.py` aus.

    python 2026-12-15_S276_dynamiktafel_trompete.py
"""
import csv
from pathlib import Path

HIER = Path(__file__).resolve().parent
TASTEN = list(range(54, 83))
MF_LAGE = 0.61  # mf bei diesem Anteil des Wegs pp -> ff (Iowa-Posaune, DT1 a)

w = {}
for z in csv.DictReader(open(HIER / "2026-12-15_S276_tu_trompete_pegel.tsv", encoding="utf-8"), delimiter="\t"):
    w.setdefault(int(z["midi"]), {})["ff" if "_ff_" in z["datei"] else "pp"] = float(z["L_dauer"])
gemessen = sorted(k for k in w if "pp" in w[k] and "ff" in w[k])


def abstand(k):
    nah = [w[q]["ff"] - w[q]["pp"] for q in gemessen if abs(q - k) <= 2]
    return sum(nah) / len(nah)


zeilen = []
for t in TASTEN:
    k = min(gemessen, key=lambda q: abs(q - t))
    pp = -abstand(k)
    mf = pp * (1 - MF_LAGE)
    tafel = {"pp": pp, "p": (pp + mf) / 2, "mf": mf, "f": mf / 2, "ff": 0.0}
    zeilen.append(f"    {t}: {{" + ", ".join(f'"{z}": {round(v, 1)}' for z, v in tafel.items()) + "},")
print("STUFEN_TROMPETE = {\n" + "\n".join(zeilen) + "\n}")
