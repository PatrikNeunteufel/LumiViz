"""S317, 36-5: die Stegadmittanzen von Violine, Viola und Cello aus Maestre, Scavone & Smith 2013, Abb. 4 (Vektorgrafik, S. 3) lesen.

Aufruf: python -X utf8 -B <diese Datei> <ms3.svg> <ziel.npz>
ms3.svg: pdftocairo -svg -f 3 -l 3 <Maestre_..._SMAC2013.pdf> ms3.svg (bleibt ausserhalb des Repos)
Schwarz = Y_hh (Streichrichtung). Betrag in dB ohne genannten Bezug, Phase in rad, Kohaerenz.
"""
import json
import pathlib
import re
import sys

import numpy as np


def paths(svg):
    for m in re.findall(r"<path([^>]*)/>", open(svg, encoding="utf-8").read()):
        stroke = re.search(r'stroke="([^"]*)"', m)
        d = re.search(r'\bd="([^"]*)"', m)
        if not stroke or not d or stroke.group(1) == "none":
            continue
        t = re.search(r'transform="matrix\(([^)]*)\)"', m)
        a = [float(v) for v in t.group(1).split(",")] if t else [1, 0, 0, 1, 0, 0]
        for part in re.split(r"(?=M)", d.group(1)):
            z = [float(v) for v in re.findall(r"-?\d+\.?\d*(?:e-?\d+)?", part)]
            if len(z) >= 4:
                x, y = np.array(z[0::2]), np.array(z[1::2][:len(z[0::2])])
                yield stroke.group(1), a[0] * x + a[2] * y + a[4], a[1] * x + a[3] * y + a[5]


def axes(all_paths):
    """Rahmen aus den langen geraden Linien: links (senkrecht) je Bild; Teilstriche links als kurze waagrechte Linien."""
    left = [(x[0], min(y), max(y)) for _, x, y in all_paths if len(x) == 2 and abs(x[0] - x[1]) < 0.01 and abs(y[0] - y[1]) > 15]
    return sorted(set((round(a, 2), round(b, 2), round(c, 2)) for a, b, c in left), key=lambda v: v[1])


def read(svg):
    p = list(paths(svg))
    boxes = [b for b in axes(p) if b[0] < 340]
    x0 = boxes[0][0]
    hticks = sorted({round(float(y[0]), 2) for _, x, y in p if len(x) == 2 and abs(y[0] - y[1]) < 0.01 and abs(min(x) - x0) < 0.1 and 0.5 < abs(x[0] - x[1]) < 6})
    xticks = [(round(float(x[0]), 2), abs(y[0] - y[1])) for _, x, y in p if len(x) == 2 and abs(x[0] - x[1]) < 0.01 and x[0] > x0 + 1 and 0.5 < abs(y[0] - y[1]) < 6]
    return p, boxes, hticks, sorted(set((a, round(b, 2)) for a, b in xticks))


# Teilstriche der Abbildung (aus `read` abgelesen): 10 und 10000 Hz unten; je Instrument -20 / -100 dB, 2 / -2 rad, Kohaerenz 1 / 0,9
X10, X10K = 379.0, 535.72
SCALE = {"violin": ((83.6, 141.4), (149.57, 173.09), (53.17, 74.8)), "viola": ((219.25, 277.14), (285.31, 308.84), (188.91, 210.55)),
         "cello": ((355.04, 413.18), (421.29, 444.62), (324.66, 346.29))}


def curve(p, box):
    """Schwarze Stuecke im Rahmen (pt), nach x geordnet: Frequenz und y."""
    xs, ys = [], []
    for c, x, y in p:
        if c == "rgb(0%, 0%, 0%)" and len(x) > 6 and y.min() > box[1] - 0.8 and y.max() < box[2] + 0.8 and x.min() > box[0] - 0.5:
            xs.append(x)
            ys.append(y)
    x, y = np.concatenate(xs), np.concatenate(ys)
    o = np.argsort(x, kind="stable")
    return 10 ** (1 + 3 * (x[o] - X10) / (X10K - X10)), y[o]


def instruments(svg):
    """Je Instrument f (Raster der Quelle: 22050 / 16384 Hz), Y komplex (dB als 20 lg gelesen), Kohaerenz."""
    p, boxes, _, _ = read(svg)
    out = {}
    for k, (name, (mag, ph, co)) in enumerate(SCALE.items()):
        f = 22050 / 16384 * np.arange(40, 7400)
        values = []
        for box, (a, b), (va, vb) in ((boxes[3 * k + 1], mag, (-20, -100)), (boxes[3 * k + 2], ph, (2, -2)), (boxes[3 * k], co, (1, 0.9))):
            x, y = curve(p, box)
            values.append(np.interp(f, x, va + (y - a) / (b - a) * (vb - va)))
        out[name] = (f, 10 ** (values[0] / 20) * np.exp(1j * values[1]), values[2])
    return out


def bodies():
    """Betrag und Leitwert der gebauten Koerper am Steg: die drei Violinen (CNSM) und das Cello (Mansour)."""
    root = pathlib.Path(__file__).resolve().parents[7] / "asset" / "loop" / "instrument_bodies"
    out = {}
    for name in ("violin_stoppani", "violin_levaggi", "violin_klimke", "cello"):
        b = json.load(open(root / f"{name}.lvinstbody", encoding="utf-8"))
        out[name] = np.array([(m["f"], m["eta"], m["bridge"][0]) for m in b["modes"]])
    return out


def admittance(f, modes):
    w, w0 = 2 * np.pi * f[:, None], 2 * np.pi * modes[None, :, 0]
    return (1j * w / (w0 ** 2 - w ** 2 + 1j * modes[None, :, 1] * w0 * w) * modes[None, :, 2] ** 2).sum(axis=1)


if __name__ == "__main__":
    data = instruments(sys.argv[1])
    if len(sys.argv) > 2:
        np.savez(sys.argv[2], **{f"{n}_{k}": v for n, z in data.items() for k, v in zip(("f", "Y", "coherence"), z)})
    edges = [110, 180, 280, 400, 560, 800, 1120, 1600, 2240, 3150, 4500, 6300, 8000]
    built = bodies()
    print("rms von |Y| je Band, dB re 1 s/kg (Quelle: Bezug nicht genannt)")
    print("Band ab Hz".ljust(26) + "".join(f"{e:7d}" for e in edges[:-1]))
    level = {}
    for name, (f, Y, c) in data.items():
        sets = {f"Maestre {name}": Y}
        if name == "violin":
            sets |= {k: admittance(f, m) for k, m in built.items() if k != "cello"}
        if name == "cello":
            sets["Mansour (gebaut)"] = admittance(f, built["cello"])
        for label, y in sets.items():
            v = [10 * np.log10(np.mean(np.abs(y[(f >= a) & (f < b)]) ** 2)) for a, b in zip(edges, edges[1:])]
            level[label] = np.array(v)
            print(label.ljust(26) + "".join(f"{x:7.1f}" for x in v))
        print("   Kohaerenz (Median)".ljust(26) + "".join(f"{np.median(c[(f >= a) & (f < b)]):7.3f}" for a, b in zip(edges, edges[1:])))
        print("   Anteil Re Y < 0".ljust(26) + "".join(f"{np.mean(Y.real[(f >= a) & (f < b)] < 0):7.2f}" for a, b in zip(edges, edges[1:])))
    cnsm = np.mean([level[k] for k in built if k != "cello"], axis=0)
    print("Violine: Maestre - CNSM (Mittel der drei)", np.round(level["Maestre violin"] - cnsm, 1), "Mittel 280-4500:", round(float((level["Maestre violin"] - cnsm)[2:10].mean()), 1))
    print("Cello: Maestre - Mansour", np.round(level["Maestre cello"] - level["Mansour (gebaut)"], 1), "Mittel 110-4500:", round(float((level["Maestre cello"] - level["Mansour (gebaut)"])[:10].mean()), 1))
