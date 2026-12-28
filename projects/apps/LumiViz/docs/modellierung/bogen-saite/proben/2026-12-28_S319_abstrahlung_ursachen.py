"""S319 (36-7): was dem Koerper je Band fehlt, in drei Ursachen zerlegt.

fehlt = (Mitte der Sammlungen - reflexionsarme) + (reflexionsarme mit der Stegkraft des Kerns - Vorgabe des Koerpers)
        + (Vorgabe - Pegel des gebauten Koerpers an den Teiltoenen)

    python 2026-12-28_S319_abstrahlung_ursachen.py <kurven.json>        (aus 2026-12-28_S319_abstrahlung_aus_stegkraft.py)
"""
import json
import math
import pathlib
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[7] / "asset/loop/instrument_bodies"))
import make_violin as v  # noqa: E402  (sets the threads before numpy)
import make_cello  # noqa: E402
import make_double_bass  # noqa: E402
import make_viola  # noqa: E402
import numpy as np  # noqa: E402

given = {n: (np.sqrt(np.array(m.EDGES[:-1]) * np.array(m.EDGES[1:])), np.array(m.RADIATION, float))
         for n, m in (("viola", make_viola), ("cello", make_cello), ("bass", make_double_bass))}
bands = [(260, 280)] + v.BANDS + [b for b, _ in v.FALL]
given["violin"] = (np.array([math.sqrt(a * b) for a, b in bands]),
                   20 * np.log10([v.RADIATIVITY_A0, *v.RADIATIVITY, *(v.LAST * 10 ** (d / 20) for _, d in v.FALL)]))
REF = dict(violin=slice(5, 9), viola=slice(4, 9), cello=slice(3, 9), bass=slice(3, 9))
curves = json.load(open(sys.argv[1]))


def line(name, x):
    print(f"  {name:44s}" + "".join(f"{y:6.1f}" if math.isfinite(y) else "     –" for y in x))


for i, ref in REF.items():
    c = curves[i]
    e = np.array(c["edges"], float)
    centre = np.sqrt(e[:-1] * e[1:])
    g = np.interp(np.log(centre), np.log(given[i][0]), given[i][1])
    g -= g[ref].mean()
    free = np.nanmean([c[q] for q in ("iowa", "tunote") if q in c], axis=0)
    mean, built = np.array(c["mean"]), np.array(c["built"])
    print(f"\n{i}")
    line("Band ab Hz", e[:-1])
    line("Sammlungen: Mitte gegen reflexionsarm", mean - free)
    line("Vorgabe: reflexionsarm gegen Vorgabe", free - g)
    line("Bau: Vorgabe gegen Pegel an den Teiltoenen", g - built)
    line("Summe: was dem Koerper fehlt", mean - built)
