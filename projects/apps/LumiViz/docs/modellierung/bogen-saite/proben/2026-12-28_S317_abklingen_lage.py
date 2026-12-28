"""S317, BO7 a: wie viel Verlust gezupften Iowa-Toenen gegen die Rechnung fehlt, je Lage und Teilton, fuer alle vier Instrumente.

Aufruf: python -X utf8 -B <diese Datei> [<double_bass.lvinstbody>]
Rechnung: r_n = r_Saite + 2 Z0 Re Y(f_n) f_1 mit dem gebauten Koerper. Messung: t_frueh / t_spaet aus 2026-12-26_S311_ziele_pizz.tsv.
Fehlend ist (r_Messung - r_Rechnung) je Umlauf, also / f_1, und als Verlustfaktor (/ (pi f_n)): ein Verlust am Ende (Finger, Steg) ist im
ersten Mass konstant ueber die Lage, ein Verlust im Innern der Saite im zweiten.
"""
import csv
import json
import pathlib
import re
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
BODIES = HERE.parents[6] / "asset" / "loop" / "instrument_bodies"
text = (HERE.parent / "2026-12-27_S313_saiten.md").read_text(encoding="utf-8")
OPEN = {"violin": dict(G=55, D=62, A=69, E=76), "viola": dict(C=48, G=55, D=62, A=69), "cello": dict(C=36, G=43, D=50, A=57), "bass": dict(E=28, A=33, D=38, G=43)}
NAMES = {"Violine": "violin", "Viola": "viola", "Cello": "cello", "Kontrabass": "bass"}
LENGTH = {"violin": 0.329, "viola": 0.370, "cello": 0.690, "bass": 1.060}
number = lambda s: float(s.replace(",", "."))
STRINGS = {}
for m in re.finditer(r"^\| (Violine|Viola|Cello|Kontrabass) ([A-G])\d \| ([\d,]+) \| ([\d,]+) \| [\d,]+ \| [\d,]+ \| ([\d,]+) \| ([\d,]+) \| ([\d,]+) \| ([\d,]+) \|", text, re.M):
    T, mass, EI, eF, eB, eA = map(number, m.groups()[2:])
    STRINGS[NAMES[m[1]], m[2]] = (T, mass * 1e-3, EI * 1e-4, eF * 1e-5, eB, eA)
FILES = {"violin": BODIES / "violin_stoppani.lvinstbody", "viola": BODIES / "viola.lvinstbody", "cello": BODIES / "cello.lvinstbody",
         "bass": pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else None}


def body(path):
    k = json.loads(pathlib.Path(path).read_text(encoding="utf-8"))["modes"]
    return np.array([[m["f"], m["eta"], m["bridge"][0] ** 2] for m in k]).T


def conductance(b, f):
    f0, eta, g = b
    w, w0 = 2 * np.pi * np.asarray(f, float)[:, None], 2 * np.pi * f0[None]
    return (1j * w / (w0 ** 2 - w ** 2 + 1j * w * w0 * eta) * g).sum(1).real


def string(inst, s, key, n):
    T, m, EI, eF, eB, eA = STRINGS[inst, s]
    L = LENGTH[inst] * 2 ** (-(key - OPEN[inst][s]) / 12)
    k = np.asarray(n) * np.pi / L
    w = np.sqrt((T * k ** 2 + EI * k ** 4) / m)
    return (T * (eF * w + eA) + EI * eB * k ** 2 * w) / (2 * (T + EI * k ** 2)), w / 2 / np.pi, np.sqrt(T / m) / 2 / L, np.sqrt(T * m)


def rows(inst):
    for t in csv.DictReader(open(HERE / "2026-12-26_S311_ziele_pizz.tsv", encoding="utf-8"), delimiter="\t"):
        if t["quelle"] == "iowa" and t["instrument"] == inst and (inst, t["saite"]) in STRINGS:
            yield t


def values(t, column):
    out = np.full(10, np.nan)
    for i in range(10):
        try:
            v, h = float(t[f"{column}{i + 1}"]), float(t[f"h{i + 1}"])
        except ValueError:
            continue
        if np.isfinite(v) and v > 0 and h > -35:
            out[i] = 6.908 / v
    return out


if __name__ == "__main__":
    n = np.arange(1, 11)
    for inst, path in FILES.items():
        if path is None:
            continue
        b = body(path)
        table = []
        for t in rows(inst):
            key = int(t["midi"])
            own, f, f1, z = string(inst, t["saite"], key, n)
            loss = 2 * z * conductance(b, f) * f1
            for i, (e, l) in enumerate(zip(values(t, "t_frueh"), values(t, "t_spaet"))):
                table.append((key - OPEN[inst][t["saite"]], i + 1, own[i], loss[i], e, l, f1, f[i], z))
        a = np.array(table, float)
        print(f"\n{inst}: Halbton ueber leer | n | Rechnung/Messung frueh, spaet | in 1,5 frueh | fehlender Verlust frueh je Umlauf (dB), als Q der Differenz | Saite / Koerper / Messung 1/s")
        for lo, hi in ((0, 0), (1, 4), (5, 9), (10, 15), (16, 24)):
            m = (a[:, 0] >= lo) & (a[:, 0] <= hi) & np.isfinite(a[:, 4])
            q = a[m]
            if len(q) < 5:
                continue
            calc = q[:, 2] + q[:, 3]
            miss = q[:, 4] - calc
            print(f"  {lo:2d}-{hi:2d} {len(q):4d}   {np.median(calc / q[:, 4]):.2f} {np.nanmedian(calc / q[:, 5]):.2f}   {100 * np.mean(abs(np.log(calc / q[:, 4])) < np.log(1.5)):3.0f} %   "
                  f"{8.686 * np.median(miss / q[:, 6]):6.3f} dB   Q {np.pi * np.median(q[:, 7] / np.where(miss > 0, miss, np.nan) if np.all(miss > 0) else 1 / np.median(miss / q[:, 7])):6.0f}   "
                  f"{np.median(q[:, 2]):.2f} / {np.median(q[:, 3]):.2f} / {np.median(q[:, 4]):.2f}")
        for part in ((1, 1), (2, 3), (4, 6), (7, 10)):
            line = f"  n {part[0]}-{part[1]}: fehlend dB je Umlauf"
            for lo, hi in ((0, 0), (1, 4), (5, 9), (10, 15), (16, 24)):
                m = (a[:, 0] >= lo) & (a[:, 0] <= hi) & (a[:, 1] >= part[0]) & (a[:, 1] <= part[1]) & np.isfinite(a[:, 4])
                q = a[m]
                line += f"   {lo}-{hi}: {8.686 * np.median((q[:, 4] - q[:, 2] - q[:, 3]) / q[:, 6]):.3f} ({len(q)})" if len(q) > 3 else f"   {lo}-{hi}: -"
            print(line)
    print("\nCello, leere Saiten: Percival (Median der drei Celli) gegen Iowa frueh / spaet (Median der Toene) und Rechnung, 1/s, n = 1 2 3 4 5 10")
    P = {"A": [(2.5, 2.5, 4.7, 4.0, 6.8, 15.7), (1.6, 3.3, 2.8, 2.9, 3.1, 6.7), (1.7, 2.4, 3.5, 3.9, 3.9, 8.3)],
         "D": [(0.8, 1.8, 3.8, 4.1, 4.9, 17.8), (1.3, 2.9, 4.2, 5.0, 7.7, 17.6), (1.8, 1.5, 3.4, 2.4, 2.9, 10.2)],
         "G": [(0.3, 1.1, 1.5, 2.0, 1.3, 6.6), (0.6, 2.4, 1.2, 1.8, 2.6, 7.6), (0.5, 2.1, 1.4, 2.2, 2.8, 7.5)],
         "C": [(0.4, 2.2, 2.8, 2.7, 4.0, 15.3), (0.4, 1.3, 1.6, 2.7, 3.3, 16.2), (0.4, 1.4, 1.3, 2.1, 3.1, 11.3)]}
    b = body(FILES["cello"])
    pick = [0, 1, 2, 3, 4, 9]
    show = lambda v: " ".join(f"{x:6.2f}" for x in v)
    for s in "CGDA":
        q = [t for t in rows("cello") if t["saite"] == s and int(t["midi"]) == OPEN["cello"][s]]
        own, f, f1, z = string("cello", s, OPEN["cello"][s], n)
        print(f"  {s}: Percival {show(np.median(P[s], axis=0))} | frueh {show(np.nanmedian([values(t, 't_frueh') for t in q], axis=0)[pick])} | spaet {show(np.nanmedian([values(t, 't_spaet') for t in q], axis=0)[pick])}"
              f" | Rechnung {show((own + 2 * z * conductance(b, f) * f1)[pick])} ({len(q)} Toene)")
